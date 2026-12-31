//
//  AIText.cpp
//  VOpenKey AI, Linux
//
#include "AIText.h"
#include "../../engine/AIAgent.h"

namespace AIText {

std::string forAddressProblem(vai::AddressProblem problem) {
    switch (problem) {
    case vai::AddressProblem::None: return "";
    case vai::AddressProblem::Empty: return "Chưa nhập địa chỉ máy chủ.";
    case vai::AddressProblem::Invalid: return "Địa chỉ không hợp lệ. Ví dụ: https://api.openai.com/v1";
    case vai::AddressProblem::HasCredentials:
        return "Địa chỉ không được chứa tên người dùng hay mật khẩu. Hãy nhập key ở ô API key.";
    case vai::AddressProblem::HasQueryOrFragment: return "Địa chỉ không được có dấu ? hay #. Chỉ nhập đến phần /v1.";
    case vai::AddressProblem::InsecureRemote:
        return "Địa chỉ ngoài internet phải dùng https để key và nội dung không bị lộ. Chỉ máy chạy cục bộ hoặc trong mạng nội bộ mới được dùng http.";
    case vai::AddressProblem::BadScheme: return "Địa chỉ phải bắt đầu bằng https:// (hoặc http:// cho máy trong mạng nội bộ).";
    }
    return "";
}

std::string forKeyProblem(vai::KeyProblem problem) {
    switch (problem) {
    case vai::KeyProblem::None: return "";
    case vai::KeyProblem::Empty: return "Chưa nhập key.";
    case vai::KeyProblem::BadCharacters: return "Key có khoảng trắng hoặc ký tự lạ ở giữa. Hãy sao chép lại cả key, không thêm gì khác.";
    case vai::KeyProblem::TooLong: return "Key dài bất thường. Hãy kiểm tra lại.";
    }
    return "";
}

static std::string detailOf(const vai::Error& error) {
    return error.detail.empty() ? "" : " (" + error.detail + ")";
}

//What went wrong with a program of the computer (Codex CLI, Claude Code CLI, Antigravity CLI), see engine/AIAgent.h
static std::string forAgentError(const vai::Error& error, const vai::Config& config, const vai::agent::Agent& program) {
    std::string name = program.displayName;
    std::string command = program.command;
    std::string detail = detailOf(error);
    switch (error.code) {
    case vai::ErrorCode::None: return "";
    case vai::ErrorCode::NoProgram: {
        std::string install = program.installHint.empty() ? std::string() : " Cài bằng: " + program.installHint + ".";
        return "Không chạy được chương trình \"" + command + "\"" + detail + "." + install +
               " Hoặc bấm \"Chọn...\" trong Cài đặt AI để chỉ đường dẫn.";
    }
    case vai::ErrorCode::Login:
        return name + " chưa đăng nhập, hoặc phiên đăng nhập đã hết hạn. Mở Terminal, chạy `" +
               program.loginHint + "` rồi thử lại." + detail;
    case vai::ErrorCode::Model:
        return name + " không dùng được model \"" + (config.model.empty() ? std::string("đang chọn") : config.model) +
               "\". Hãy chọn model khác trong Cài đặt AI, hoặc để \"Tự động\"." + detail;
    case vai::ErrorCode::Effort:
        return name + " không nhận mức suy nghĩ \"" + config.effort +
               "\" cho model này. Chọn mức khác, hoặc \"Mặc định của chương trình\", trong Cài đặt AI." + detail;
    case vai::ErrorCode::OldProgram:
        return name + " không nhận một tùy chọn mà VOpenKey AI dùng: bản của chương trình có thể quá cũ, hoặc đã đổi cách gọi. "
                      "Cập nhật chương trình rồi thử lại." + detail;
    case vai::ErrorCode::RateLimit:
        return name + " báo đã hết hạn mức hoặc bị giới hạn tốc độ. Thử lại sau, hoặc chọn model nhẹ hơn." + detail;
    case vai::ErrorCode::Network:
        return name + " không kết nối được tới dịch vụ. Kiểm tra mạng rồi thử lại." + detail;
    case vai::ErrorCode::Timeout:
        return name + " không trả lời sau 10 phút nên đã bị dừng. Thử mức suy nghĩ thấp hơn, hoặc model nhẹ hơn.";
    case vai::ErrorCode::TooMuch:
        if (error.detail == "arguments")
            return "Chữ quá dài để gửi cho " + name + " (chương trình này chỉ nhận chữ qua dòng lệnh, Linux giới hạn khoảng 120.000 byte). "
                   "Hãy chọn đoạn ngắn hơn hoặc dùng Codex CLI / Claude Code CLI.";
        return name + " trả về quá nhiều chữ nên đã bị dừng. Thử lại với yêu cầu ngắn hơn.";
    case vai::ErrorCode::NoPicture: {
        std::string said = error.detail.empty() ? std::string() : " (" + name + " nói: \"" + error.detail + "\")";
        return name + " không tạo ra ảnh nào. Thử mô tả khác, hoặc chọn model khác." + said;
    }
    case vai::ErrorCode::BadPicture:
        return "Không đọc được ảnh mà " + name + " đã tạo (" + error.detail + ").";
    case vai::ErrorCode::Cancelled: return "Đã dừng.";
    case vai::ErrorCode::Empty: return name + " không trả về nội dung nào. Thử lại, hoặc đổi model." + detail;
    case vai::ErrorCode::Server:
        if (!error.detail.empty())
            return name + " báo lỗi: " + error.detail;
        return name + " dừng bất ngờ (mã " + std::to_string(error.status) + ") mà không nói lý do. Thử chạy `" + command +
               "` trong Terminal để xem.";
    default:
        return name + " báo lỗi." + detail;
    }
}

std::string forError(const vai::Error& error, const vai::Config& config) {
    const vai::agent::Agent* program = vai::agent::find(config.provider.id);
    if (program != NULL)
        return forAgentError(error, config, *program);
    std::string name = displayName(config.provider);
    std::string model = config.model;
    switch (error.code) {
    case vai::ErrorCode::None: return "";
    case vai::ErrorCode::NoKey:
        return "Chưa có API key của " + name + " trên máy này. Vào Cài đặt AI để nhập.";
    case vai::ErrorCode::BadAddress: return forAddressProblem(vai::AddressProblem::Invalid);
    case vai::ErrorCode::BadKey: return forKeyProblem(vai::KeyProblem::BadCharacters);
    case vai::ErrorCode::Authentication:
        return name + " không chấp nhận key này, hoặc key không có quyền dùng model \"" + model + "\". Kiểm tra lại key trong Cài đặt AI." +
               detailOf(error);
    case vai::ErrorCode::RateLimit:
        return "Đã vượt giới hạn yêu cầu hoặc hết hạn mức của " + name + ". Thử lại sau, hoặc kiểm tra gói sử dụng." + detailOf(error);
    case vai::ErrorCode::Model:
        return "Không tìm thấy model \"" + model + "\" hoặc địa chỉ máy chủ sai. Hãy chọn model khác trong Cài đặt AI." +
               detailOf(error);
    case vai::ErrorCode::Server:
        if (error.status >= 300 && error.status < 400)
            return "Máy chủ chuyển hướng sang địa chỉ khác nên VOpenKey AI dừng lại để không gửi key đi nơi khác. Hãy sửa địa chỉ máy chủ trong Cài đặt AI.";
        if (error.status >= 500)
            return "Máy chủ AI đang gặp sự cố (mã " + std::to_string(error.status) + "). Thử lại sau." + detailOf(error);
        if (error.status > 0)
            return "Máy chủ từ chối yêu cầu (mã " + std::to_string(error.status) + ")." + detailOf(error);
        return "AI báo lỗi: " + error.detail;
    case vai::ErrorCode::Network: return error.detail;
    case vai::ErrorCode::Cancelled: return "Đã dừng.";
    case vai::ErrorCode::Empty: return "AI không trả về nội dung nào. Thử lại, hoặc đổi model.";
    case vai::ErrorCode::Rejected:
        return name + " từ chối yêu cầu này (" + error.detail + ").";
    default: //the codes of the programs of the computer only come with those (forAgentError)
        break;
    }
    return "";
}

std::string noteForProvider(const std::string& id) {
    if (id == "qwen")
        return "Địa chỉ mặc định là máy chủ quốc tế. Tài khoản ở Trung Quốc dùng dashscope.aliyuncs.com.";
    if (id == "openrouter")
        return "Một key dùng được nhiều AI. Tên model có dạng nhà-cung-cấp/tên-model.";
    if (id == "ollama")
        return "Chạy trên máy này, không cần key. Chưa có model thì bấm \"Cài AI chạy trên máy...\" ở dưới.";
    if (id == "lmstudio")
        return "Chạy trên máy này, không cần key. Bật Local Server trong LM Studio.";
    if (id == "custom")
        return "Cho llama.cpp, vLLM, LocalAI hoặc dịch vụ khác. Địa chỉ dạng https://máy-chủ/v1. Key để trống nếu máy chủ không đòi.";
    //programs of the computer: signed in by themselves, so no key; run in an empty folder with nothing but text allowed
    if (id == "codex-cli")
        return "Dùng Codex CLI đã đăng nhập sẵn trên máy, không cần API key. Chương trình chạy trong thư mục tạm trống, không có công cụ, "
               "không ghi tệp, không lưu phiên. Nút \"Tạo ảnh\" của trợ lý AI dùng kỹ năng tạo ảnh của Codex.";
    if (id == "claude-cli")
        return "Dùng Claude Code CLI đã đăng nhập sẵn trên máy, không cần API key. Chương trình chạy ở chế độ chỉ viết chữ, "
               "trong thư mục tạm trống, không lưu phiên.";
    if (id == "agy-cli")
        return "Dùng Antigravity CLI đã đăng nhập sẵn trên máy, không cần API key. Chương trình chỉ nhận chữ qua dòng lệnh nên đoạn văn dài tối đa "
               "khoảng 120.000 byte. Lưu ý: Antigravity CLI tự lưu mỗi lần hỏi thành một cuộc trò chuyện trong thư mục của nó; "
               "VOpenKey AI không xóa được.";
    return "";
}

std::string displayName(const vai::Provider& provider) {
    const std::string& id = provider.id;
    if (id == "ollama") return "Ollama (chạy trên máy)";
    if (id == "lmstudio") return "LM Studio (chạy trên máy)";
    if (id == "custom") return "Khác (tương thích OpenAI)";
    return provider.name;
}

} // namespace AIText
