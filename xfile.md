# TÀI LIỆU PHÂN TÍCH VÀ THIẾT KẾ HỆ THỐNG: xFile

* **Tên phần mềm:** xFile

* **Loại ứng dụng:** Trình quản lý và đọc tệp tin đa khung (Folder Tree + Dual-Pane File Manager & Viewer) trên Windows

* **Mục tiêu cốt lõi:** Tốc độ phản hồi tức thì, kiến trúc gọn nhẹ (chiếm dụng RAM < 20 MB), tối ưu hóa thao tác bằng bàn phím và chuột, hỗ trợ xem trước tệp ngay trong mỗi khung.

## 1. Tổng quan Kiến trúc & Công nghệ Đề xuất

Để đảm bảo tiêu chí **nhanh, gọn nhẹ, ít tốn RAM**, xFile được thiết kế theo kiến trúc Native trên nền tảng Windows:

* **Ngôn ngữ lập trình:** C++20 (kết hợp Win32 API / WTL)

* **Kiến trúc xử lý:** Đa luồng bất đồng bộ (Asynchronous Multi-threading). Tách biệt hoàn toàn luồng giao diện (UI Thread) với luồng đọc/ghi đĩa (I/O Worker Threads) và luồng nạp biểu tượng/xem trước (Thumbnail & Preview Threads).

* **Tối ưu hóa hiển thị:** 
  * Sử dụng kỹ thuật **Virtual ListView (`LVS_OWNERDATA`)** cho 2 khung danh sách file để mở thư mục chứa hàng trăm nghìn file trong vài mili-giây mà không tốn bộ nhớ.
  * Sử dụng cơ chế **Lazy Loading (Nạp lười)** cho **Cây thư mục (`SysTreeView32`)**: chỉ truy vấn thư mục con khi người dùng nhấn mở rộng (expand) một nhánh, tránh quét toàn bộ ổ cứng gây treo máy.

## 2. Phân tích Chức năng Hệ thống

Các chức năng của **xFile** được chia thành 4 nhóm chính từ cốt lõi đến nâng cao:

### Nhóm 1: Giao diện & Điều hướng (Core UI & Navigation)

1. **Bố cục 3 cột linh hoạt (Folder Tree + Dual-Pane):**

   * **Cột Cây thư mục (Folder Tree - chiếm ~1/3 chiều rộng màn hình bên trái):** Hiển thị `This PC` cùng các ổ đĩa C:, D: và thư mục con. Đồng bộ với khung danh sách file đang kích hoạt (Active Pane), có ô lịch sử thư mục ở phía dưới; cây bật/tắt bằng `Alt + T`, lịch sử bật/tắt bằng `F10`.

   * **2 Khung duyệt file độc lập (Left Pane & Right Pane - chiếm ~2/3 chiều rộng còn lại):** Ngăn cách với Cây thư mục và ngăn cách với nhau qua các thanh chia tỷ lệ linh hoạt (Splitter Bars), hỗ trợ kéo thả hoặc chuyển nhanh tỷ lệ. Mỗi khung có Preview riêng theo chiều rộng tương ứng; kéo thanh chia để thay đổi kích thước vùng xem trước.

   * Hỗ trợ chế độ duyệt theo Tab (Multi-tab) trên mỗi cửa sổ danh sách file để làm việc đồng thời với nhiều thư mục.

2. **Thanh công cụ & Điều hướng nhanh:**

   * Thanh chọn ổ đĩa nhanh (Drive Bar) hiển thị dung lượng trống/tổng dung lượng.

   * Thanh đường dẫn (Breadcrumb Bar) cho phép nhấp nhảy cấp thư mục hoặc gõ trực tiếp đường dẫn.

   * Lịch sử điều hướng (`Back`, `Forward`, `Up one level`) và danh sách thư mục yêu thích (`Bookmarks / Hotlist`).

3. **Chế độ hiển thị & Sắp xếp:**

   * Chế độ xem chi tiết (Details: Tên, Phần mở rộng, Kích thước, Ngày sửa đổi, Thuộc tính) và chế độ xem thu nhỏ (Thumbnails cho thư mục ảnh/video).

   * Tùy chọn hiển thị/ẩn file hệ thống và file ẩn (`Hidden/System files`).

### Nhóm 2: Thao tác Quản lý File Cơ bản (File Operations)

1. **Các thao tác tiêu chuẩn (Chuẩn phím tắt Norton/Total Commander):**

   * `F2`: Đổi tên tệp hoặc thư mục đang chọn.

   * `F3`: Tìm kiếm tên tệp/thư mục trong thư mục hiện tại. Có thể gõ ký tự khi focus danh sách để nhảy tới mục có tên bắt đầu bằng ký tự đó (không phân biệt hoa thường).

   * `F4`: Mở mục đang chọn bằng ứng dụng mặc định.

   * `F5`: Đưa các mục đã chọn vào danh sách chờ sao chép; chuyển sang thư mục đích và nhấn `F9` để dán.

   * `F6`: Di chuyển mục sang khung đối diện; `Shift + F6` đổi tên mục đang chọn.

   * `F7`: Tạo thư mục mới (New Folder).

   * `F8` / `Delete`: Xóa file vào thùng rác (hoặc `Shift + Delete` để xóa vĩnh viễn); `F10` bật/tắt lịch sử thư mục.

2. **Bộ xử lý tác vụ nền (Background Task Queue):**

   * Khi Copy/Move dung lượng lớn, hiển thị cửa sổ tiến trình gọn nhẹ có biểu đồ tốc độ (MB/s), thời gian còn lại, nút Tạm dừng (Pause) và Hủy (Cancel).

   * Xử lý xung đột file thông minh: Ghi đè (Overwrite), Bỏ qua (Skip), Tự động đổi tên (Auto-rename), hoặc So sánh kích thước/thời gian trước khi quyết định.

### Nhóm 3: Preview tích hợp

Preview hiển thị trong từng khung, không mở cửa sổ Quick View độc lập:

1. **Chế độ hiển thị:**

   * Mỗi khung có vùng Preview riêng, rộng theo khung đó; kéo thanh chia để điều chỉnh chiều cao.

2. **Định dạng hỗ trợ đọc trực tiếp:**

   * Nội dung văn bản hiển thị tối đa 64 KB đầu tiên; tệp nhị phân hiển thị các byte đầu ở dạng hex.


### Nhóm 4: Công cụ Tiện ích Nâng cao (Power User Tools)

1. **Tìm kiếm siêu tốc (Fast Search):**

   * Tìm kiếm theo tên file (hỗ trợ Wildcard `*`, `?` và Regex) và tìm kiếm chuỗi ký tự bên trong nội dung file.

   * Tích hợp đọc trực tiếp **NTFS MFT (Master File Table)** (tùy chọn nâng cao) để tìm kiếm toàn bộ ổ cứng trong dưới 1 giây.

2. **Đổi tên hàng loạt (Multi-Rename Tool - `Ctrl + M`):**

   * Cho phép đổi tên hàng trăm file cùng lúc theo quy tắc: thêm số thứ tự, thay thế chuỗi ký tự, đổi chữ hoa/thường, chèn ngày tháng.

3. **Tính toán & Kiểm tra toàn vẹn dữ liệu:**

   * Tự động tính dung lượng thực tế của thư mục (`Spacebar` hoặc `Alt + Shift + Enter`).

   * Tính và đối chiếu mã băm (`MD5`, `SHA-1`, `SHA-256`).

4. **Tùy chỉnh giao diện:**

   * Chuyển giao diện sáng/tối và ngôn ngữ tiếng Việt/tiếng Anh từ menu `View`.

## 3. Thiết kế Giao diện Người dùng (UI Wireframe)

Bố cục màn hình chính của **xFile** được chia làm 3 vùng theo chiều ngang: **1/3 bên trái** dành cho Cây thư mục hiện tại giúp quan sát cấu trúc tổng thể, và **2/3 bên phải** chia đôi cho 2 cửa sổ thao tác file độc lập:

```
+---------------------------------------------------------------------------------------------------+
| [File]  [Edit]  [View]  [Commands]  [Tools]  [Help]                                       [_][□][X]|
+---------------------------------------------------------------------------------------------------+
| [C:] [D:] [E:] | [Tree] [Back] [Up] [Refresh] [Search] [Multi-Rename] [Terminal]                  |
+-------------------------------+---------------------------------+---------------------------------+
| Folder Tree (~1/3)            | C:\Projects\xFile\src\    [★][v]| D:\Backup\Documents\      [★][v]|
+-------------------------------+---------------------------------+---------------------------------+
| [-] This PC                   | Name            | Ext  | Size   | Name            | Ext  | Size   |
|  +--[+] Local Disk (C:)       |-----------------|------|--------|-----------------|------|--------|
|  |   +--[+] Program Files     | [..]            |<DIR> |        | [..]            |<DIR> |        |
|  |   +--[-] Projects          | [core]          |<DIR> |        | Report_2026.pdf | pdf  | 2.4 MB |
|  |       +--[-] xFile         | [ui]            |<DIR> |        | Notes.md        | md   |  14 KB |
|  |           +--[>] src       | main.cpp        | cpp  | 12 KB  | Archive.zip     | zip  | 145 MB |
|  |           +--[+] docs      | file_engine.h   | h    |  8 KB  |                 |      |        |
|  +--[-] Data (D:)             |                 |      |        |                 |      |        |
|      +--[>] Backup            |                 |      |        |                 |      |        |
|          +--[+] Documents     |                 |      |        |                 |      |        |
+-------------------------------+---------------------------------+---------------------------------+
| C:\Projects\xFile\src         | Selected: 1 file (12 KB)        | Selected: 0 files / Free: 120 GB|
+---------------------------------------------------------------------------------------------------+
| [F2 Rename] [F3 Search] [F4 Edit] [F5 Copy] [F6 Move] [F7 MkDir] [F8 Delete] [F9 Paste] [F10 History] [Alt+T Tree] |
+---------------------------------------------------------------------------------------------------+

```

## 4. Thiết kế Kiến trúc Phần mềm (Module Architecture)

Hệ thống được phân tách thành 4 tầng (Layers) rõ ràng để dễ dàng bảo trì và mở rộng:

```
+-------------------------------------------------------------------+
|                     1. PRESENTATION LAYER (UI)                    |
|  - MainWindow, MultiSplitterContainer (1/3 Tree + 2/3 Dual-Pane)  |
|  - FolderTreeView (SysTreeView32), VirtualListView, TabControl    |
|  - Per-pane PreviewPanel (Text/Hex), FunctionKeyBar               |
+---------------------------------+---------------------------------+
                                  | (Events / Sync Navigation)
+---------------------------------v---------------------------------+
|                    2. APPLICATION & COMMAND LAYER                 |
|  - NavigationSyncManager (Đồng bộ đường dẫn Tree <-> Active Pane) |
|  - CommandDispatcher (Xử lý phím tắt, điều phối Copy/Move/Delete) |
|  - TaskQueueManager (Quản lý tiến trình chạy nền & xung đột file) |
|  - ConfigManager (Lưu thiết lập ra file xFile.ini gọn nhẹ)        |
+---------------------------------+---------------------------------+
                                  | (Async Requests)
+---------------------------------v---------------------------------+
|                    3. VIRTUAL FILE SYSTEM (VFS)                   |
|  - LocalFileSystem (Win32 API: FindFirstFileEx, CopyFileEx)       |
|  - ArchiveFileSystem (Đọc cấu trúc ZIP/7z như thư mục thật)       |
|  - MemoryMappedReader (Đọc file lớn từng phần để xem trước)       |
+---------------------------------+---------------------------------+
                                  | (System Calls)
+---------------------------------v---------------------------------+
|                    4. OS ABSTRACTION & CACHE                      |
|  - SystemIconCache (Lưu trữ HICON theo phần mở rộng file)         |
|  - DirectoryWatcher (Dùng ReadDirectoryChangesW tự động làm mới)  |
+-------------------------------------------------------------------+

```

## 5. Chiến lược Tối ưu Hiệu năng & Bộ nhớ (RAM < 20 MB)

Để đạt được mục tiêu chạy siêu nhẹ trên mọi cấu hình máy tính Windows:

1. **Nạp lười Cây thư mục (Lazy-Loading Tree Nodes):**

   * Cây thư mục chỉ nạp danh sách ổ đĩa gốc khi khởi động. Các nhánh thư mục con chỉ được quét khi người dùng mở rộng nút (`TVN_ITEMEXPANDING`), giúp tiết kiệm tối đa RAM và CPU.

2. **Quản lý Icon thông minh (Icon Caching):**

   * Không nạp icon riêng lẻ cho từng file. Sử dụng bảng băm (`Hash Map`) ánh xạ phần mở rộng (`.txt`, `.cpp`, `.pdf`) tới `System Image List` của Windows. Chỉ nạp icon riêng biệt đối với các file thực thi (`.exe`, `.ico`, `.lnk`).

3. **Đọc file lớn bằng Memory-Mapped Files (`CreateFileMapping`):**

   * Preview chỉ đọc tối đa 64 KB văn bản đầu tiên; tìm kiếm tên trong thư mục hiện tại được gọi bằng `F3`.

4. **Không dùng Registry, lưu cấu hình bằng file `xFile.ini`:**

   * Lưu cả tỷ lệ chia khung (mặc định 1/3 cho Tree, 2/3 chia đôi cho 2 Pane) và trạng thái mở rộng thư mục vào `xFile.ini`, giúp phần mềm có tính di động hoàn toàn (**Portable**).

5. **Cập nhật thư mục theo sự kiện hệ điều hành:**

   * Sử dụng API `ReadDirectoryChangesW` của Windows để lắng nghe sự thay đổi trong thư mục đang mở, tự động cập nhật cả Cây thư mục và Danh sách file mà không cần quét lại toàn bộ ổ đĩa.

## 6. Lộ trình Phát triển Đề xuất (Milestones)

* ** Xây dựng khung cửa sổ chính, 2 khung `Virtual ListView`, điều hướng ổ đĩa/thư mục, hiển thị icon hệ thống và các phím tắt cơ bản (`F5`, `F6`, `F7`, `F8`).
* ** Tích hợp Preview riêng theo từng khung, hỗ trợ văn bản và byte hex; thao tác sao chép F5/dán F9 và đổi tên F2.
* ** Bổ sung duyệt theo Tab, công cụ Tìm kiếm file, Đổi tên hàng loạt (`Multi-Rename`) và duyệt file nén (`.zip`).
* ** Tinh chỉnh mức tiêu thụ RAM, tối ưu tốc độ khởi động (< 100ms), hỗ trợ Dark Mode và đóng gói bản Portable.
* ** Giao diện có tiếng Anh - Việt. Duyệt file Hỗ trợ tốt cho tiếng Việt.