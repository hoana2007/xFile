<div align="center">

# xFile

**Trình quản lý tệp Windows gọn nhẹ – nhanh, trực quan và tối ưu thao tác**

Quản lý tệp thuận tiện với hai khung duyệt độc lập, cây thư mục, xem trước nội dung và hỗ trợ tiếng Việt.

[**Tải xFile**](../../releases) · [Báo lỗi](../../issues) · [Đóng góp](../../pulls)

</div>

---

## Giới thiệu

**xFile** là ứng dụng quản lý và xem trước tệp dành cho Windows, được phát triển bằng **C++20** và **Win32 API**. Phần mềm tập trung vào trải nghiệm gọn nhẹ, khả năng điều hướng nhanh và thao tác trực tiếp bằng bàn phím hoặc chuột.

Giao diện gồm cây thư mục và hai khung duyệt tệp độc lập, giúp bạn dễ dàng xem, sao chép hoặc di chuyển dữ liệu giữa các thư mục. xFile hỗ trợ đường dẫn Unicode, bao gồm tên tệp và thư mục tiếng Việt.

## Tính năng chính

- **Dual-pane:** Duyệt hai thư mục song song trong hai khung độc lập.
- **Folder Tree:** Cây thư mục hiển thị `This PC` và các ổ đĩa trên máy tính.
- **Kéo thả:** Kéo thả tệp/thư mục giữa hai khung, cây thư mục và Windows Explorer.
- **Preview tích hợp:** Xem trước nội dung ngay trong từng khung; có thể bật hoặc tắt trong menu **Xem / View**.
- **Nhiều chế độ hiển thị:** Chi tiết, Danh sách và Lưới biểu tượng.
- **Tìm kiếm nhanh:** Tìm tên tệp trong thư mục hiện tại bằng `F3`.
- **Lịch sử điều hướng:** Lưu lịch sử và thư mục gần nhất của cả hai khung; khôi phục khi mở lại ứng dụng.
- **Dark Mode:** Hỗ trợ giao diện tối.
- **Song ngữ:** English (mặc định) và Tiếng Việt.
- **Unicode:** Hỗ trợ đường dẫn và tên tệp/thư mục có dấu tiếng Việt.

## Giao diện

> Có thể bổ sung ảnh chụp giao diện tại `docs/screenshots/` và thay đường dẫn ảnh bên dưới khi dự án có ảnh minh họa.

<!--
<p align="center">
  <img src="docs/screenshots/xfile-main.png" alt="Giao diện xFile" width="900">
</p>
-->

## Tải xuống và cài đặt

xFile hiện được cung cấp dưới dạng ứng dụng Windows `.exe`. Nếu dự án chưa phát hành bộ cài đặt riêng, bạn có thể sử dụng bản chạy độc lập (portable) mà không cần cài đặt theo kiểu truyền thống.

### Cách 1: Tải bản phát hành (khuyến nghị)

1. Mở trang [Releases](../../releases) của dự án.
2. Chọn phiên bản mới nhất.
3. Trong phần **Assets**, tải gói dành cho Windows x64, thường có tên chứa `xFile` và `windows-x64`.
4. Nếu tệp tải về là `.zip`, nhấn chuột phải và chọn **Extract All... / Giải nén tất cả**.
5. Mở thư mục vừa giải nén và chạy `xFile.exe`.

**Lưu ý:** Chỉ tải phần mềm từ trang phát hành chính thức của dự án. Nếu trang Releases chưa có phiên bản nào, hãy dùng Cách 2 để lấy bản build từ GitHub Actions hoặc tự biên dịch theo hướng dẫn bên dưới.

### Cách 2: Tải bản build từ GitHub Actions

Dự án có cấu hình GitHub Actions để build ứng dụng cho Windows x64 khi có sự kiện push, pull request hoặc khi workflow được chạy thủ công.

1. Mở tab [Actions](../../actions).
2. Chọn workflow build Windows tương ứng.
3. Mở một lần chạy đã hoàn tất thành công (trạng thái **Success**).
4. Tìm mục **Artifacts** ở cuối trang.
5. Tải artifact có tên `xFile-windows-x64`.
6. Giải nén tệp ZIP và chạy `xFile.exe`.

Artifact chỉ xuất hiện khi workflow đã chạy và hoàn tất thành công. Tên workflow hoặc cách bố trí có thể thay đổi theo cấu hình repository.

### Cách 3: Tự build từ mã nguồn

**Yêu cầu**

- Windows 10 hoặc Windows 11.
- Visual Studio 2022.
- Trong Visual Studio Installer, cài workload **Desktop development with C++**.
- CMake phiên bản **3.20 trở lên**.
- Git (nếu clone mã nguồn từ GitHub).

**Các bước thực hiện**

1. Clone repository hoặc tải mã nguồn về máy.
2. Mở **Developer PowerShell for VS 2022**.
3. Di chuyển đến thư mục gốc của dự án (thư mục chứa `CMakeLists.txt`).
4. Chạy các lệnh:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

5. Sau khi build thành công, chạy tệp:

```text
build\Release\xFile.exe
```

Nếu lệnh `cmake` không được nhận diện, hãy kiểm tra CMake đã được cài đặt và đã có trong `PATH`, hoặc mở Developer PowerShell của Visual Studio.

## Hướng dẫn sử dụng

### Hai khung duyệt tệp

- Khung đang thao tác được gọi là **khung hoạt động**.
- Nhấn `Tab` để chuyển giữa khung trái và khung phải.
- Chọn thư mục hoặc ổ đĩa trên cây thư mục để điều hướng.
- Có thể kéo thả mục giữa hai khung hoặc với Windows Explorer.

### Sao chép tệp giữa hai khung

1. Chọn một hoặc nhiều tệp/thư mục ở khung nguồn.
2. Nhấn `F5` để đưa các mục vào danh sách chờ sao chép nội bộ của xFile.
3. Nhấn `Tab` để chuyển sang khung đích.
4. Mở thư mục đích và nhấn `F9` để dán.

Danh sách chờ sao chép có thể được sử dụng để dán nhiều lần.

### Tìm kiếm và chọn nhanh

- Nhấn `F3` để tìm kiếm tên tệp trong thư mục hiện tại.
- Khi danh sách tệp đang được focus, gõ ký tự để chuyển đến mục có tên bắt đầu bằng ký tự đó.
- Tính năng chọn nhanh không phân biệt chữ hoa và chữ thường. Gõ lặp ký tự đầu sẽ lần lượt chuyển qua các mục có cùng chữ cái bắt đầu.

### Xem trước và tùy chỉnh giao diện

- Mở menu **Xem / View** để bật hoặc tắt Preview.
- Chọn chế độ **Chi tiết / Details**, **Danh sách / List** hoặc **Lưới biểu tượng / Icon Grid**.
- Sử dụng menu giao diện để chuyển Dark Mode và ngôn ngữ English/Tiếng Việt.
- Nhấn `F10` để bật hoặc tắt lịch sử thư mục.

## Danh sách phím tắt

| Phím | Chức năng |
|---|---|
| `F2` | Đổi tên tệp hoặc thư mục đang chọn |
| `F3` | Tìm kiếm trong thư mục hiện tại |
| `F4` | Mở mục đang chọn bằng ứng dụng mặc định |
| `F5` | Đưa mục đã chọn vào danh sách chờ sao chép |
| `F6` | Di chuyển mục đã chọn sang khung bên kia |
| `Shift + F6` | Đổi tên mục đang chọn |
| `F7` | Tạo thư mục mới |
| `F8` / `Delete` | Xóa mục đã chọn |
| `F9` | Dán các mục đã đưa vào danh sách chờ bằng `F5` |
| `F10` | Bật/tắt lịch sử thư mục |
| `Alt + T` | Bật/tắt cây thư mục |
| `Tab` | Chuyển đổi giữa hai khung |
| `Ctrl + D` | Chế độ xem Chi tiết |
| `Ctrl + L` | Chế độ xem Danh sách |
| `Ctrl + G` | Chế độ xem Lưới biểu tượng |
| `Ctrl + O` | Mở mục đang chọn |
| `Alt + X` | Thoát xFile |

## Dữ liệu và thiết lập

xFile tự lưu một số thiết lập để khôi phục trạng thái làm việc ở lần khởi động tiếp theo.

- **Vị trí lưu:** `%LOCALAPPDATA%\xFile\settings.ini`
- **Dữ liệu lưu:** Chế độ hiển thị, ngôn ngữ, thư mục hiện tại và lịch sử điều hướng của hai khung.
- **Gỡ ứng dụng:** Vì bản phát hành portable không cần trình cài đặt, bạn có thể đóng xFile và xóa thư mục chứa `xFile.exe`. Nếu muốn xóa cả thiết lập cá nhân, xóa thêm thư mục `%LOCALAPPDATA%\xFile`.

> Xóa thư mục thiết lập sẽ làm mất lịch sử và tùy chọn đã lưu. Thao tác này không xóa các tệp dữ liệu trong những thư mục bạn đã duyệt.

## Báo lỗi và đóng góp

Nếu phát hiện lỗi hoặc muốn đề xuất tính năng:

- Tạo [Issue](../../issues) và mô tả cách tái hiện lỗi.
- Gửi [Pull Request](../../pulls) nếu bạn muốn đóng góp mã nguồn.

Khi báo lỗi, hãy cung cấp phiên bản Windows, các bước thực hiện và thông báo lỗi (nếu có).

## Công nghệ

- **Ngôn ngữ:** C++20
- **Nền tảng:** Windows
- **API giao diện và hệ thống:** Win32 API, Windows Common Controls, Windows Shell API
- **Build system:** CMake
- **CI:** GitHub Actions (Windows x64)

## Giấy phép

Thông tin giấy phép sẽ được công bố tại tệp `LICENSE` của repository. Nếu repository chưa có tệp này, vui lòng liên hệ người duy trì dự án trước khi phân phối hoặc sử dụng lại mã nguồn.

---

<div align="center">

**xFile — Quản lý tệp đơn giản, tập trung vào tốc độ và hiệu quả.**

</div>
