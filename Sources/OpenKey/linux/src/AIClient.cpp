//
//  AIClient.cpp
//  VOpenKey AI, Linux
//
#include "AIClient.h"
#include "AIAgentRunner.h"
#include "AIText.h"
#include "Http.h"
#include "LocalAI.h"
#include "Ui.h"
#include <thread>

namespace {

const long kIdleSeconds = 45, kListIdleSeconds = 20;    //between two pieces of data, not for the whole answer
const long kLocalIdleSeconds = 180;                     //a model on this computer is read from the disk before its first word

//what went wrong on the way, in words
std::string networkMessage(const Http::Result& result, const vai::Config& config, const std::string& url) {
    std::string host = vai::parseUrl(url).host;
    if (host.empty())
        host = "máy chủ";
    switch (result.failure) {
    case Http::Result::Timeout:
        return "Máy chủ không trả lời kịp. Thử lại, hoặc kiểm tra mạng.";
    case Http::Result::NoConnection:
        if (config.provider.isLocal)
            return "Không kết nối được tới " + host + ". " + AIText::displayName(config.provider) + " đã chạy chưa, và địa chỉ có đúng không?";
        return "Không kết nối được tới " + host + ". Kiểm tra mạng và địa chỉ máy chủ.";
    case Http::Result::Certificate:
        return "Không thiết lập được kết nối an toàn tới " + host + " (chứng chỉ không hợp lệ).";
    default:
        return "Lỗi mạng (" + vai::redact(result.error, config.key) + "). Kiểm tra kết nối rồi thử lại.";
    }
}

Http::Request transportOf(const vai::HttpRequest& request, long idle) {
    Http::Request transport;
    transport.method = request.method;
    transport.url = request.url;
    transport.headers = request.headers;
    transport.body = request.body;
    transport.idleTimeout = idle;
    return transport;
}

void runModels(const AIClient::Request& request, const vai::Config& config, const vai::HttpRequest& http, const AIClient::Callbacks& callbacks) {
    Http::Result result = Http::perform(transportOf(http, kListIdleSeconds), request);
    std::vector<std::string> names;
    std::string message;
    if (!result.error.empty()) {
        message = networkMessage(result, config, http.url);
    } else if (result.status < 200 || result.status >= 300) {
        message = AIText::forError(vai::errorForStatus((int)result.status, result.body, config), config);
    } else {
        names = vai::modelNames(result.body, config);
        if (names.empty())
            message = "Máy chủ không trả về danh sách model nào. Bạn vẫn có thể nhập tên model bằng tay.";
    }
    AIClient::deliver(request, [callbacks, names, message]() { callbacks.models(names, message); });
}

void runText(const AIClient::Request& request, const vai::Config& config, const vai::HttpRequest& http, const AIClient::Callbacks& callbacks) {
    vai::StreamParser parser(config.provider.protocol);
    vai::Error streamError;
    bool streaming = false;
    unsigned pieces = 0;
    std::string whole;
    std::function<void(const std::vector<std::string>&)> tell = [&](const std::vector<std::string>& texts) {
        for (const std::string& text : texts) {
            pieces++;
            AIClient::deliver(request, [callbacks, text]() { callbacks.text(text); });
        }
    };
    //the server on this computer does not run until something needs it
    if (config.provider.id == "ollama" && LocalAI::isOurAddress(config.baseUrl)) {
        std::string problem = LocalAI::ensureServer(request);
        if (!problem.empty()) {
            vai::Error error(vai::ErrorCode::Network, problem);
            AIClient::deliver(request, [callbacks, error, problem]() { callbacks.done(error, problem); });
            return;
        }
    }
    Http::Request transport = transportOf(http, config.provider.isLocal ? kLocalIdleSeconds : kIdleSeconds);
    transport.started = [&](const std::string& type) { streaming = type.find("event-stream") != std::string::npos; };
    transport.received = [&](const char* bytes, size_t count) {
        if (!streaming) {
            whole.append(bytes, count);
            return whole.size() < (1u << 20);
        }
        tell(parser.feed(std::string(bytes, count), streamError));
        return streamError.ok();          //nothing more to read after an error
    };
    Http::Result result = Http::perform(transport, request);

    vai::Error error;
    std::string message;
    if (!streamError.ok()) {
        error = streamError;
        error.detail = vai::redact(error.detail, config.key);
        message = error.code == vai::ErrorCode::Rejected ? AIText::forError(error, config) : "AI báo lỗi: " + error.detail;
    } else if (!result.error.empty()) {
        message = networkMessage(result, config, http.url);
        error = vai::Error(vai::ErrorCode::Network, message);
    } else if (result.status < 200 || result.status >= 300) {
        error = vai::errorForStatus((int)result.status, result.body, config);
        message = AIText::forError(error, config);
    } else {
        if (streaming) {
            tell(parser.flush());         //what was held back in case it was a tag
        } else {                          //the whole answer in one piece
            std::string text = vai::StreamParser::textOfCompleteAnswer(whole, config.provider.protocol, error);
            error.detail = vai::redact(error.detail, config.key);
            if (!error.ok())
                message = "AI báo lỗi: " + error.detail;
            else if (!text.empty())
                tell(std::vector<std::string>(1, text));
        }
        if (error.ok() && pieces == 0) {
            error = vai::Error(vai::ErrorCode::Empty);
            message = AIText::forError(error, config);
        }
    }
    AIClient::deliver(request, [callbacks, error, message]() { callbacks.done(error, message); });
}

} // namespace

namespace AIClient {

void cancel(Request& request) {
    if (request)
        request->store(true);
    request.reset();
}

void deliver(const Request& request, const std::function<void()>& action) {
    Ui::later([request, action]() {
        if (!request->load())
            action();
    });
}

Request generate(const vai::Config& config, const std::string& prompt, const Callbacks& callbacks, std::string& reason) {
    if (config.provider.protocol == vai::Protocol::Agent) //a program of the computer, not a server
        return AIAgentRunner::start(AIAgentRunner::Mode::Text, config, prompt, callbacks, reason);
    vai::HttpRequest http;
    vai::Error error;
    if (!vai::buildRequest(config, prompt, http, error)) {
        reason = AIText::forError(error, config);
        return Request();
    }
    Request request = Http::newCancel();
    std::thread(runText, request, config, http, callbacks).detach();
    return request;
}

Request listModels(const vai::Config& config, const Callbacks& callbacks, std::string& reason) {
    if (config.provider.protocol == vai::Protocol::Agent)
        return AIAgentRunner::start(AIAgentRunner::Mode::Models, config, "", callbacks, reason);
    vai::HttpRequest http;
    vai::Error error;
    if (!vai::buildModelsRequest(config, http, error)) {
        reason = AIText::forError(error, config);
        return Request();
    }
    Request request = Http::newCancel();
    std::thread(runModels, request, config, http, callbacks).detach();
    return request;
}

Request generateImage(const vai::Config& config, const std::string& text, const Callbacks& callbacks, std::string& reason) {
    if (config.provider.protocol != vai::Protocol::Agent) {
        reason = "Chỉ tạo được ảnh khi dùng Codex CLI.";
        return Request();
    }
    return AIAgentRunner::start(AIAgentRunner::Mode::Picture, config, text, callbacks, reason);
}

Request checkLogin(const vai::Config& config, const Callbacks& callbacks, std::string& reason) {
    return AIAgentRunner::start(AIAgentRunner::Mode::Login, config, "", callbacks, reason);
}

} // namespace AIClient
