//
//  Http.cpp
//  VOpenKey AI, Linux
//
#include "Http.h"
#include "App.h"
#include <curl/curl.h>
#include <mutex>

namespace {

const size_t kMaxErrorBody = 64 * 1024;
const size_t kMaxBody = 32 * 1024 * 1024;

struct Transfer {
    CURL* curl;
    const Http::Request* request;
    Http::Result* result;
    std::atomic<bool>* cancel;
    bool begun;
};

size_t bodyArrived(char* bytes, size_t size, size_t count, void* data) {
    Transfer* transfer = (Transfer*)data;
    size_t length = size * count;
    long status = 0;
    curl_easy_getinfo(transfer->curl, CURLINFO_RESPONSE_CODE, &status);
    transfer->result->status = status;
    bool good = status >= 200 && status < 300;
    if (good && !transfer->begun && transfer->request->started) {
        char* type = NULL;
        curl_easy_getinfo(transfer->curl, CURLINFO_CONTENT_TYPE, &type);
        transfer->request->started(type ? type : "");
    }
    transfer->begun = true;
    if (good && transfer->request->received)
        return transfer->request->received(bytes, length) ? length : 0;
    size_t limit = good ? kMaxBody : kMaxErrorBody;
    if (transfer->result->body.size() + length > limit) {
        if (good)
            return 0;
        length = limit - transfer->result->body.size();
        transfer->result->body.append(bytes, length);
        return size * count;
    }
    transfer->result->body.append(bytes, length);
    return length;
}

int progressed(void* data, curl_off_t expected, curl_off_t, curl_off_t, curl_off_t) {
    Transfer* transfer = (Transfer*)data;
    transfer->result->expectedBytes = expected;
    return transfer->cancel->load() ? 1 : 0;
}

} // namespace

namespace Http {

Cancel newCancel() {
    return std::make_shared<std::atomic<bool> >(false);
}

Result perform(const Request& request, const Cancel& cancel) {
    static std::once_flag once;
    std::call_once(once, []() { curl_global_init(CURL_GLOBAL_DEFAULT); });
    Result result;
    CURL* curl = curl_easy_init();
    if (!curl) {
        result.error = "curl";
        return result;
    }
    Transfer transfer = {curl, &request, &result, cancel.get(), false};
    curl_slist* headers = NULL;
    for (const std::pair<std::string, std::string>& header : request.headers)
        headers = curl_slist_append(headers, (header.first + ": " + header.second).c_str());
    headers = curl_slist_append(headers, "Expect:");
    char message[CURL_ERROR_SIZE] = "";
    curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, ("VOpenKey-AI/" + App::version()).c_str());
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http,https"); //which addresses may be http is decided by the callers
    curl_easy_setopt(curl, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, request.followRedirects ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, request.idleTimeout);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, bodyArrived);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, progressed);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer);
    curl_easy_setopt(curl, CURLOPT_ERRORBUFFER, message);
    if (request.method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.data());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t)request.body.size());
    }
    if (request.method == "DELETE") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
        curl_easy_setopt(curl, CURLOPT_COPYPOSTFIELDS, request.body.c_str());
    }
    CURLcode code = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &result.status);
    if (code != CURLE_OK) {
        result.error = *message ? message : curl_easy_strerror(code);
        result.failure = code == CURLE_OPERATION_TIMEDOUT ? Result::Timeout
                       : code == CURLE_COULDNT_CONNECT || code == CURLE_COULDNT_RESOLVE_HOST || code == CURLE_GOT_NOTHING ? Result::NoConnection
                       : code == CURLE_PEER_FAILED_VERIFICATION || code == CURLE_SSL_CONNECT_ERROR ? Result::Certificate : Result::Other;
    }
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return result;
}

} // namespace Http
