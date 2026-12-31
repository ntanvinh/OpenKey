# VOpenKey AI for Linux
Bản Linux có bộ gõ và các công cụ giống bản Windows, dùng chung phần lõi `Sources/OpenKey/engine`. Chương trình là một bộ gõ của **IBus**, giao diện viết bằng GTK 3.

## Yêu cầu
- Ubuntu 24.04 trở lên, hoặc bản dựa trên nó (Linux Mint 22...). Gói `.deb` cần thư viện từ Ubuntu 24.04.
- IBus 1.5.27 trở lên.

## Cài đặt
Tải [VOpenKey-linux-amd64.deb](https://github.com/ntanvinh/OpenKey/releases/latest/download/VOpenKey-linux-amd64.deb) (luôn là bản mới nhất), rồi:
```
sudo apt install ./VOpenKey-linux-amd64.deb
```
Mở **VOpenKey AI** từ menu ứng dụng, rồi chọn VOpenKey AI làm bộ gõ ngay trong bảng điều khiển. Trên Cinnamon và GNOME, nút này cũng thêm VOpenKey AI vào danh sách bộ gõ của hệ thống. Chương trình đang mở từ trước khi cài IBus có thể phải mở lại mới gõ được. Nếu VOpenKey AI không có trong danh sách bộ gõ, hãy đăng xuất rồi đăng nhập lại.

## Tính năng
Kiểu gõ Telex, VNI, Simple Telex; năm bảng mã; kiểm tra chính tả, gõ tắt, gõ nhanh, loại trừ ứng dụng và chuyển mã như bản Windows. Biểu tượng khay cho biết đang gõ Việt hay Anh.

| Tính năng | Phím tắt mặc định |
|---|---|
| Chuyển Việt / Anh | `Alt+Z` |
| Thanh gợi ý từ (mặc định tắt): `Tab` chọn gợi ý đầu, `Alt+1`...`Alt+5` chọn gợi ý khác | |
| Snippet | `Ctrl+Alt+S` |
| Đổi chữ hoa thường cho đoạn đang chọn, cũng tự hiện khi bôi đen | `Ctrl+Alt+C` |
| Khôi phục từ không phải tiếng Việt | `Ctrl+Alt+R` |
| Trợ lý AI | `Ctrl+Alt+A` |
| Từ điển | `Ctrl+Alt+D` |

**AI chạy trên máy:** Cài đặt AI > *Cài AI chạy trên máy...* gợi ý model hợp với máy, tải Ollama từ trang phát hành chính thức (kiểm tra mã SHA-256) vào thư mục dữ liệu của VOpenKey AI, tải model và chạy thử. Không cần quyền quản trị. Nếu máy đã có Ollama thì dùng bản đó.

**Máy chủ MCP:** `vopenkey --mcp`, để chương trình AI đọc trạng thái và đổi thiết lập cơ bản của VOpenKey AI. Với Claude Code: `claude mcp add vopenkey_ai -- vopenkey --mcp`.

API key được lưu trong kho khoá của máy (libsecret, ví dụ GNOME Keyring), không nằm trong file cài đặt.

Dữ liệu nằm ở `~/.local/share/VOpenKey`, cài đặt ở `~/.config/VOpenKey/settings.ini`.

## Giới hạn
- **Wayland** không cho một chương trình làm vài việc mà X11 cho phép:
    - Phím tắt chỉ chạy khi con trỏ đang ở một ô nhập chữ. Để dùng ở mọi nơi, hãy đặt phím tắt của hệ thống cho lệnh như `vopenkey --ai`, `vopenkey --snippets`, `vopenkey --dictionary` (xem `man vopenkey`).
    - Thanh gợi ý và danh sách đổi chữ hoa thường hiện trong khung của IBus. Danh sách này không tự hiện khi bôi đen, và chỉ mở được ở chương trình cho bộ gõ biết chữ đang chọn (ví dụ xed; GNOME Text Editor thì không).
- Chữ đang gõ có gạch chân cho đến khi hết từ trong terminal, Firefox, Thunderbird, và các chương trình Wayland nhận bộ gõ qua desktop (như Chrome, ứng dụng GTK 4). Các chương trình này không cho bộ gõ sửa chữ đã gửi, hoặc sửa sai chỗ khi gõ nhanh.
- Chưa thử trên KDE Plasma.
- Trình kiểm tra bản mới chỉ báo và mở trang tải về, không tự cài.

## Build
Trên Ubuntu 24.04:
```
sudo apt install build-essential cmake pkg-config libgtk-3-dev libibus-1.0-dev libatspi2.0-dev libayatana-appindicator3-dev libcurl4-openssl-dev libsecret-1-dev
scripts/build-linux.sh
```
Gói nằm ở `dist/VOpenKey-<phiên bản>-linux-<kiến trúc>.deb`.

## Test
Test đầu cuối chạy trong container: mỗi test có màn hình ảo, D-Bus, IBus và thư mục người dùng riêng, nên không đụng đến phiên làm việc đang mở. Test gõ phím thật vào chương trình thật (Mousepad, FeatherPad, xterm, GNOME Terminal, và Chrome nếu máy có) rồi đọc lại chữ. Dịch vụ AI, Codex, Ollama và trang phát hành trên GitHub là bản giả lập.
```
docker build -t vopenkey-linux-test Sources/OpenKey/linux/tests
mkdir -p build && docker run --rm -v "$PWD:/src:ro" -v "$PWD/build:/build" vopenkey-linux-test \
    bash -c "cmake -S /src/Sources/OpenKey/linux -B /build -DCMAKE_INSTALL_PREFIX=/usr && make -C /build -j8"
Sources/OpenKey/linux/tests/run-e2e.sh vopenkey-linux-test build out                  # tất cả
THEME=dark Sources/OpenKey/linux/tests/run-e2e.sh vopenkey-linux-test build out test_windows.py
```
Ảnh chụp và nhật ký nằm trong thư mục `out`. `tests/test-package.sh` cài gói `.deb` trong container, gõ thử rồi gỡ.

## Giấy phép
GPL, như bản gốc OpenKey của tác giả Mai Vũ Tuyên.
