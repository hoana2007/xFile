<div align="center">

# xFile

**Trình quản lý tệp Windows gọn nhẹ – nhanh, trực quan và tối ưu thao tác**

Hai khung duyệt độc lập, cây thư mục, kéo thả hai chiều, phím tắt kiểu Norton Commander và hỗ trợ tiếng Việt.

[**Tải xFile**](../../releases) · [Báo lỗi](../../issues) · [Đóng góp](../../pulls)

</div>

---

## Giới thiệu

**xFile** là ứng dụng quản lý và xem trước tệp dành cho Windows, viết bằng **C++20** và **Win32 API** (không dùng framework ngoài, RAM thường trú ~27 MB). Giao diện gồm cây thư mục và hai khung duyệt tệp độc lập, cho phép xem, sao chép, cắt, di chuyển dữ liệu giữa các thư mục một cách nhanh chóng.

xFile hỗ trợ đầy đủ đường dẫn Unicode, bao gồm tên tệp và thư mục tiếng Việt.

## Tính năng chính

- **Dual-pane:** hai khung duyệt song song, `Tab` để chuyển khung hoạt động.
- **Cây thư mục:** hiển thị `This PC`, các ổ đĩa và thư mục con, nạp lười (chỉ quét khi mở rộng nhánh).
- **Kéo thả hai chiều:**
  - Kéo **trong cùng một khung danh sách** (cùng thư mục cha) lên một thư mục con: **di chuyển** tệp/thư mục (giữ `Ctrl` để sao chép).
  - Kéo **sang khung duyệt khác, Cây thư mục hoặc ứng dụng khác**: **sao chép** (giữ `Shift` để di chuyển).
  - Thả vào đúng vị trí cũ (cùng thư mục cha) hoặc vào chính thư mục nguồn: bỏ qua, không báo lỗi.
  - Thả tệp/thư mục lên một **thư mục ở Cây thư mục** để chép vào thư mục đó (thư mục đích được tô sáng khi kéo lên).
  - Từ **cây thư mục** vào khung duyệt, vào cây, hoặc ra **Windows Explorer / màn hình nền / ứng dụng khác**.
  - Thả lên một **hàng thư mục** trong danh sách để chép vào chính thư mục đó (kể cả hàng `..`).
  - Nhận tệp/thư mục kéo **từ Explorer, màn hình nền hoặc ứng dụng khác** vào khung duyệt và Cây thư mục.
  - Khi thả sang Explorer, xFile gửi kèm `Preferred DropEffect` nên Explorer thực hiện đúng copy/move thay vì tự đoán.
- **Clipboard:** `Ctrl+C` (sao chép), `Ctrl+X` (cắt), `Ctrl+V` (dán). Dữ liệu cũng được ghi vào Clipboard theo chuẩn `CF_HDROP` nên dán được sang Explorer/ứng dụng khác.
- **Dán tại chỗ tự đổi tên:** dán ngay trong thư mục nguồn sẽ tạo bản sao có tên `... - Copy`, nếu đã tồn tại thì `... - Copy (2)`, `... - Copy (3)`…
- **Preview tích hợp:** xem nội dung tệp (tối đa 64 KB, nhị phân hiển thị hex) ngay trong từng khung; bật/tắt trong menu **Xem**.
- **Chế độ hiển thị:** Chi tiết, Danh sách, Lưới biểu tượng; sắp xếp theo Tên / Loại / Kích thước / Ngày sửa đổi.
- **Tìm kiếm nhanh:** `F3` tìm theo tên trong thư mục hiện tại; gõ ký tự khi danh sách đang focus để nhảy tới mục tương ứng.
- **Lịch sử điều hướng:** lưu lịch sử và thư mục gần nhất của cả hai khung, khôi phục khi mở lại.
- **Menu chuột phải:**
  - Trên một mục: **menu ngữ cảnh gốc của Windows** (giống Explorer) — *Open*, *Open with*, *Send to*, *Cut*/*Copy*, *Create shortcut*, *Delete*, *Properties* và mục của phần mềm đã cài (7-Zip, Git…). xFile chèn thêm ở trên cùng: **Mở trong khung hiện tại**, **Sao chép sang khung bên kia**, **Di chuyển sang khung bên kia**.
  - Trên **vùng trống**: **menu nền gốc của Windows** (giống Explorer) — *Xem*, *Sắp xếp theo*, *Làm mới*, *Thuộc tính*… xFile thay mục *Dán* và *Tạo mới* của shell bằng **Dán**, **Tạo tệp mới** và **Tạo thư mục mới** ở đầu menu; mục *Tạo mới* của shell bị bỏ để tránh menu con rỗng.
  - Trên **cây thư mục**: Mở trong khung đang dùng/trái/phải, **Sao chép**, **Cắt**, **Dán** (tác động lên chính thư mục được bấm).
- **Dark Mode**, **song ngữ** English/Tiếng Việt, **Unicode**.

## Yêu cầu hệ thống

- Windows 10 hoặc Windows 11 (x64).
- Visual Studio 2022 với workload **Desktop development with C++**, hoặc toolchain MinGW-w64 (xem bên dưới).
- CMake 3.20 trở lên.

## Build trên Windows

### Cách 1: Visual Studio 2022 (khuyến nghị)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
build\Release\xFile.exe
```

### Cách 2: MinGW-w64 (dùng khi máy không có MSVC)

```bash
cmake -S . -B build -G "Unix Makefiles" \
  -DCMAKE_MAKE_PROGRAM=/c/msys64/usr/bin/make.exe \
  -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe \
  -DCMAKE_RC_COMPILER=C:/msys64/ucrt64/bin/windres.exe
cmake --build build --parallel
build/xFile.exe
```

Bản dựng này chỉ dùng Win32 API + các thư viện hệ thống (`comctl32`, `shell32`, `shlwapi`, `ole32`, `user32`, `gdi32`), không cần runtime ngoài.

## Hướng dẫn sử dụng

### Điều hướng

- Nhấn `Tab` để chuyển giữa khung trái và khung phải; khung đang thao tác là **khung hoạt động**.
- Gõ đường dẫn vào ô phía trên mỗi khung rồi `Enter` để nhảy trực tiếp.
- Chọn thư mục trên cây để điều hướng khung hoạt động.
- `Backspace` hoặc `Alt + ↑` để lên thư mục cha; `Enter` hoặc nháy đúp để mở mục.

### Sao chép / cắt / dán

1. Chọn một hoặc nhiều tệp/thư mục ở khung nguồn.
2. `Ctrl+C` để **sao chép** hoặc `Ctrl+X` để **cắt**. Nội dung cũng được ghi vào Clipboard nên dán được sang Explorer.
3. `Tab` sang khung đích, mở thư mục đích.
4. `Ctrl+V` để **dán**. Nếu đang cắt, các mục sẽ được **di chuyển** và danh sách chờ được xóa sau khi dán.

**Dán tại chỗ:** dán ngay trong thư mục nguồn sẽ tạo bản sao có tên mới chứa chữ `Copy`:

```
BaoCao.txt      ->  BaoCao - Copy.txt
BaoCao.txt      ->  BaoCao - Copy (2).txt   (nếu bản Copy đã tồn tại)
ThuMuc          ->  ThuMuc - Copy
```

Nếu đang **cắt** mà dán lại đúng thư mục cũ, xFile không làm gì (không tạo bản sao, không báo lỗi) và chỉ xóa trạng thái cắt.

`F5` / `F9` là hai phím tương đương `Ctrl+C` / `Ctrl+V` của danh sách chờ nội bộ.

### Xem trước và tùy chỉnh

- Menu **Xem**: bật/tắt Preview, Cây thư mục, Lịch sử thư mục, Giao diện tối, Ngôn ngữ.
- Chế độ hiển thị: **Chi tiết / Danh sách / Lưới biểu tượng** (cũng có trong menu **Xem → Kiểu hiển thị**).
- Kéo các thanh chia để đổi tỉ lệ Cây | Khung trái | Khung phải và chiều cao vùng Preview.

## Danh sách phím tắt

| Phím | Chức năng |
|---|---|
| `F1` | Mở hộp thoại Giới thiệu (Help → About) |
| `F2` | Đổi tên mục đang chọn |
| `F3` | Tìm kiếm trong thư mục hiện tại |
| `F4` | Mở mục đang chọn bằng ứng dụng mặc định |
| `F5` / `Ctrl + C` | Sao chép mục đang chọn (đồng thời ghi vào Clipboard) |
| `Ctrl + X` | Cắt mục đang chọn; dán ở thư mục khác sẽ di chuyển |
| `F6` | Di chuyển mục sang khung bên kia |
| `Shift + F6` | Đổi tên mục đang chọn |
| `F7` | Tạo thư mục mới |
| `F8` / `Delete` | Xóa mục đã chọn (vào Thùng rác; `Shift` để xóa vĩnh viễn) |
| `F9` / `Ctrl + V` | Dán; dán tại chỗ sẽ tạo bản sao có tên `... - Copy` |
| `F10` | Bật/tắt lịch sử thư mục |
| `Alt + T` | Bật/tắt cây thư mục |
| `Tab` | Chuyển đổi giữa hai khung |
| `Ctrl + D` / `Ctrl + L` / `Ctrl + G` | Chế độ xem Chi tiết / Danh sách / Lưới biểu tượng |
| `Ctrl + O` | Mở mục đang chọn |
| `Backspace` / `Alt + ↑` | Lên thư mục cha |
| `Alt + X` | Thoát xFile |

## Menu

Thanh menu rút gọn còn **Tệp · Xem · Lệnh · Công cụ · Trợ giúp**.

Menu **Lệnh** gộp toàn bộ thao tác thường dùng, sắp theo nhóm:

```
Đổi tên              F2
Tìm kiếm             F3
Mở / Sửa             F4
Di chuyển            F6
──────────
Tạo thư mục          F7
Xóa                  F8
Lịch sử thư mục      F10
──────────
Sao chép             F5 / Ctrl+C
Cắt                  Ctrl+X
Dán                  F9 / Ctrl+V
```

## Dữ liệu và thiết lập

- **Vị trí:** `%LOCALAPPDATA%\xFile\settings.ini` (UTF-16, portable – không dùng Registry).
- **Nội dung lưu:** chế độ hiển thị, ngôn ngữ, thư mục hiện tại và lịch sử điều hướng của hai khung.
- **Gỡ bỏ:** đóng xFile và xóa thư mục chứa `xFile.exe`; muốn xóa cả thiết lập cá nhân thì xóa thêm `%LOCALAPPDATA%\xFile`.

## Bản Linux (Ubuntu) — đang hoàn thiện

Thư mục [`linux/`](linux/) chứa bản port **GTK3** cho Ubuntu, cùng cấu trúc hai khung + cây thư mục:

- `linux/main.cpp` – toàn bộ ứng dụng (GTK3 / GIO, C++20).
- `linux/CMakeLists.txt` – cấu hình build qua `pkg-config gtk+-3.0`.
- `linux/build.sh` – script build Release.

**Tính năng đã có trong mã nguồn Linux:** hai khung duyệt + cây thư mục nạp lười, thanh đường dẫn, sắp xếp theo cột, `Ctrl+C`/`Ctrl+X`/`Ctrl+V` (gồm dán tại chỗ `... - Copy`), `F1`–`F9`, `Tab`, `Backspace`, `Alt + ↑`, kéo thả `text/uri-list` giữa hai khung / từ cây / thả lên hàng thư mục / **thả vào thư mục ở Cây** / sang Nautilus, màn hình nền, và nhận kéo thả từ ứng dụng ngoài, menu chuột phải trên mục (kèm **Open With** lấy danh sách ứng dụng theo loại tệp từ GIO, **Move to Trash**) và trên vùng trống (tạo tệp, tạo thư mục).

**Chưa port (có chủ ý):** preview nội dung tệp, chế độ tối, lịch sử thư mục `F10`, đồng bộ Clipboard với ứng dụng ngoài (kéo thả vẫn dùng được).

**Trạng thái:** đã build và chạy thử thành công trên **Ubuntu thật** qua GitHub Actions (`ubuntu-latest`, GTK 3.24): **0 lỗi, 0 cảnh báo** với `-Wall -Wextra`, smoke test dưới Xvfb khởi động cửa sổ bình thường, không có lỗi `CRITICAL` của GTK. Mã nguồn cũng build sạch với GTK 3.24.52 trên MinGW-w64. Cách build thủ công trên Ubuntu:

```bash
sudo apt install build-essential cmake libgtk-3-dev
cd linux && ./build.sh
./build/xFile
```

### Build tự động trên Ubuntu (GitHub Actions)

Workflow [`.github/workflows/linux.yml`](.github/workflows/linux.yml) dựng bản Linux trên `ubuntu-latest` mỗi khi push, mở pull request hoặc chạy tay:

1. Cài `build-essential`, `cmake`, `libgtk-3-dev`, `xvfb`.
2. In phiên bản `g++`, `cmake`, `gtk+-3.0` để đối chiếu.
3. Chạy `linux/build.sh` (Release, `-Wall -Wextra`).
4. **Smoke test headless:** chạy `xvfb-run -a ./build/xFile` trong 15 giây; job fail nếu ứng dụng thoát bất thường hoặc GTK báo `CRITICAL` khi khởi động.
5. Đăng binary thành artifact **`xFile-linux-x64`**.

Cách dùng:

```bash
# đẩy mã nguồn kèm workflow lên GitHub
git add .github/workflows/linux.yml linux README.md
git commit -m "Add Ubuntu GTK3 build"
git push
```

Sau đó mở tab **Actions → Linux (Ubuntu) build**, chọn lần chạy mới nhất rồi tải `xFile-linux-x64` ở mục **Artifacts** cuối trang. Muốn chạy lại mà không cần commit: **Actions → Linux (Ubuntu) build → Run workflow**.

> Binary sinh ra trên Ubuntu 24.04 cần GTK3 runtime (`sudo apt install libgtk-3-0`). Nếu chạy trên bản Ubuntu cũ hơn mà báo lỗi `GLIBC_2.xx not found`, hãy build lại bằng `linux/build.sh` ngay trên máy đó.

## Cấu trúc dự án

```
CMakeLists.txt        cấu hình build cho Windows
src/main.cpp          toàn bộ ứng dụng Win32 (UI, thao tác tệp, drag & drop, i18n)
src/resources.rc      icon + manifest
src/resource.h        ID tài nguyên
linux/main.cpp        bản port GTK3 cho Ubuntu
linux/CMakeLists.txt  cấu hình build cho Linux
linux/build.sh        script build Linux
.github/workflows/    CI: Windows (build.yml, c-cpp.yml) và Ubuntu GTK3 (linux.yml)
```

## Công nghệ

- **Ngôn ngữ:** C++20
- **Windows:** Win32 API, Windows Common Controls, Shell API, OLE Drag & Drop, CMake
- **Linux:** GTK3, GIO, CMake
- **CI:** GitHub Actions (Windows x64, Ubuntu + GTK3)

## Báo lỗi và đóng góp

- Tạo [Issue](../../issues) kèm phiên bản Windows/Ubuntu, các bước tái hiện và thông báo lỗi.
- Gửi [Pull Request](../../pulls) nếu muốn đóng góp mã nguồn.

## Giấy phép

Thông tin giấy phép sẽ được công bố tại tệp `LICENSE` của repository. Nếu repository chưa có tệp này, vui lòng liên hệ người duy trì dự án trước khi phân phối hoặc sử dụng lại mã nguồn.

---

<div align="center">

**xFile — Quản lý tệp đơn giản, tập trung vào tốc độ và hiệu quả.**

</div>
