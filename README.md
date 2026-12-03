# xFile

xFile là trình quản lý tệp Windows gọn nhẹ, viết bằng C++20 và Win32 API. Giao diện có hai khung duyệt tệp, cây thư mục và chế độ English (mặc định)/tiếng Việt. Tên thư mục và đường dẫn Unicode, bao gồm tiếng Việt, được hỗ trợ và lưu trong lịch sử.

## Tính năng

- Duyệt tệp bằng hai khung độc lập; cây thư mục có `This PC` và các ổ đĩa.
- Kéo thả tệp/thư mục giữa hai khung, cây thư mục và Windows Explorer.
- Preview nội dung ngay trong từng khung; có thể bật/tắt từ menu **Xem**.
- Lịch sử thư mục bên dưới cây thư mục, bật/tắt bằng `F10`.
- Đổi giữa chế độ Chi tiết, Danh sách và Lưới biểu tượng trong menu **Xem**.
- Tự lưu lịch sử và thư mục cuối của hai khung khi thoát; khôi phục khi mở lại. Cài đặt được lưu tại `%LOCALAPPDATA%\xFile\settings.ini`.
- Phím tắt: `Alt+X` thoát, `Ctrl+D` Chi tiết, `Ctrl+L` Danh sách, `Ctrl+G` Lưới biểu tượng, `Ctrl+O` mở mục đang chọn.
- Giao diện tối và ngôn ngữ tiếng Việt/English.
- Tìm kiếm tên tệp trong thư mục hiện tại.
- Khi focus vào danh sách tệp, gõ ký tự để nhảy tới tên tệp/thư mục bắt đầu bằng ký tự đó; không phân biệt hoa thường. Gõ lặp ký tự đầu sẽ lần lượt chuyển qua các mục trùng chữ cái.

## Phím tắt

| Phím | Thao tác |
| --- | --- |
| `F2` | Đổi tên tệp hoặc thư mục đang chọn |
| `F3` | Tìm kiếm trong thư mục hiện tại |
| `F4` | Mở mục đang chọn bằng ứng dụng mặc định |
| `F5` | Đưa các mục đã chọn vào danh sách chờ sao chép |
| `F6` | Di chuyển mục đã chọn sang khung bên kia |
| `Shift+F6` | Đổi tên mục đang chọn |
| `F7` | Tạo thư mục mới |
| `F8` / `Delete` | Xóa mục đã chọn |
| `F9` | Dán các mục từ danh sách F5 vào thư mục của khung đang hoạt động |
| `F10` | Bật/tắt lịch sử thư mục |
| `Alt+T` | Bật/tắt cây thư mục |
| `Tab` | Chuyển giữa hai khung tệp |

Để sao chép, chọn tệp/thư mục ở khung nguồn và nhấn `F5`, chuyển sang khung đích rồi nhấn `F9`. Danh sách chờ có thể được dán nhiều lần; thao tác này dùng bộ nhớ tạm bên trong xFile.

## Build trên Windows

Yêu cầu Visual Studio 2022 (Desktop development with C++) và CMake 3.20 trở lên.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Sau khi build, chạy `build\Release\xFile.exe`.

GitHub Actions tự build cấu hình Windows x64 cho mỗi lần push, pull request hoặc chạy thủ công. File EXE được tải lên dưới dạng artifact `xFile-windows-x64`.
