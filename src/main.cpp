#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <ole2.h>

#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <cwctype>
#include <cwchar>
#include <cstdint>
#include <limits>
#include <initializer_list>
#include "resource.h"

// ============================================================================
// ID Control & Phím tắt
// ============================================================================
enum ControlID {
    ID_TREE_VIEW = 1001,
    ID_LEFT_PATH,
    ID_RIGHT_PATH,
    ID_LEFT_LIST,
    ID_RIGHT_LIST,
    ID_STATUS_BAR,
    ID_BTN_F2 = 2037,
    ID_BTN_F3 = 2003,
    ID_BTN_F4 = 2004,
    ID_BTN_F5 = 2005,
    ID_BTN_F6 = 2006,
    ID_BTN_F7 = 2007,
    ID_BTN_F8 = 2008,
    ID_BTN_F9 = 2038,
    ID_BTN_TREE = 2009,
    ID_VIEW_PREVIEW = 2010,
    ID_TOOL_BACK = 2011,
    ID_TOOL_UP = 2012,
    ID_TOOL_REFRESH = 2013,
    ID_TOOL_SEARCH = 2014,
    ID_TOOL_RENAME = 2015,
    ID_TOOL_TERMINAL = 2016,
    ID_MENU_EXIT = 2017,
    ID_MENU_ABOUT = 2018,
    ID_CTX_OPEN = 2020,
    ID_CTX_EDIT = 2022,
    ID_CTX_COPY = 2023,
    ID_CTX_MOVE = 2024,
    ID_CTX_RENAME = 2025,
    ID_CTX_DELETE = 2026,
    ID_CTX_NEW_FOLDER = 2027,
    ID_CTX_PROPERTIES = 2028,
    ID_TREE_OPEN_ACTIVE = 2030,
    ID_TREE_OPEN_LEFT = 2031,
    ID_TREE_OPEN_RIGHT = 2032,
    ID_HISTORY_LIST = 2033,
    ID_VIEW_DARK = 2034,
    ID_LANGUAGE_ENGLISH = 2035,
    ID_LANGUAGE_VIETNAMESE = 2036,
    ID_VIEW_HISTORY = 2040,
    ID_VIEW_DETAILS = 2041,
    ID_VIEW_LIST = 2042,
    ID_VIEW_GRID = 2043,
    ID_CTX_CUT = 2044,
    ID_TREE_COPY = 2045,
    ID_TREE_CUT = 2046,
    ID_TREE_PASTE = 2047,
    ID_CTX_NEW_FILE = 2048,
    ID_CTX_PASTE = 2049,
    ID_DRIVE_BASE = 4000
};

struct FileEntry {
    std::wstring name;
    std::wstring ext;
    uint64_t size = 0;
    FILETIME lastWriteTime{};
    DWORD attributes = 0;
    bool isDirectory = false;
    bool isParentLink = false;
    int cachedIconIndex = -1;
};

struct PaneState {
    HWND hPathEdit = nullptr;
    HWND hListView = nullptr;
    std::wstring currentDir;
    std::vector<FileEntry> entries;
    std::vector<std::wstring> history;
    size_t historyIndex = 0;
    int sortColumn = 0;
    bool sortAscending = true;
};

struct MenuDrawData {
    std::wstring text;
    bool separator = false;
    bool topLevel = false;
    bool hasSubmenu = false;
};

// ============================================================================
// Biến toàn cục trạng thái ứng dụng (Gọn nhẹ, không dùng thư viện ngoài)
// ============================================================================
HINSTANCE g_hInst = nullptr;
HWND g_hMainWnd = nullptr;
HWND g_hTreeView = nullptr;
HWND g_hHistoryLabel = nullptr;
HWND g_hHistoryList = nullptr;
HWND g_hStatusBar = nullptr;
HWND g_hFuncBtns[10] = {};
HWND g_hPreviewLabel[2] = {};
HWND g_hPreviewText[2] = {};
std::vector<HWND> g_hDriveBtns;
std::vector<wchar_t> g_driveLetters;
std::vector<HWND> g_hToolbarBtns;

PaneState g_panes[2];
int g_activePane = 0; // 0: Trái, 1: Phải
int g_dragSourcePane = -1; // Khung danh sách đang kéo (0/1), -1 nếu kéo từ Cây hoặc ứng dụng khác

bool g_showTree = true;
bool g_showHistory = true;
bool g_showPreview = false;
bool g_darkMode = false;
bool g_english = true;
int g_viewMode = LV_VIEW_DETAILS;
std::wstring g_settingsFilePath;
std::wstring g_startupRestoreWarning;
std::vector<std::wstring> g_copyBuffer;
bool g_copyIsCut = false;
float g_treeRatio = 0.28f;   // ~1/3 chiều rộng màn hình cho Cây thư mục
float g_paneSplitRatio = 0.5f; // Chia đôi phần 2/3 còn lại cho 2 khung file
float g_previewRatio = 0.34f;
int g_draggingSplitter = 0;  // 0: None, 1: Tree|Left, 2: Left|Right, 3: List|Preview
HBRUSH g_hWindowBrush = nullptr;
HBRUSH g_hControlBrush = nullptr;
HBRUSH g_hMenuBrush = nullptr;
HBRUSH g_hButtonBrush = nullptr;
HBRUSH g_hButtonBorderBrush = nullptr;

HIMAGELIST g_hSysImageListSmall = nullptr;
HIMAGELIST g_hSysImageListLarge = nullptr;
std::unordered_map<std::wstring, int> g_extIconCache;
HFONT g_hUIFont = nullptr;
HFONT g_hMonoFont = nullptr;

const wchar_t* UiText(const wchar_t* vietnamese, const wchar_t* english) {
    return g_english ? english : vietnamese;
}

void RefreshHistoryList();
void ApplyTheme();
HMENU CreateMainMenu();
void MakeMenuDark(HMENU menu, bool topLevel);
void FreeMenuDrawData(HMENU menu);
void SetMenuBackgroundRecursive(HMENU menu);
bool DrawButtonItem(const DRAWITEMSTRUCT* draw);
LRESULT CALLBACK PromptDialogProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR referenceData);
void UpdateStatusBar();
void UpdatePreview(int paneIdx);

void UpdateLocalizedControls() {
    const wchar_t* toolbarLabels[] = {
        UiText(L"Cây", L"Tree"), UiText(L"Quay lại", L"Back"), UiText(L"Lên", L"Up"),
        UiText(L"Làm mới", L"Refresh"), UiText(L"Tìm kiếm", L"Search"),
        UiText(L"Đổi tên nhiều", L"Batch rename"), L"Terminal"
    };
    const wchar_t* functionLabels[] = {
        UiText(L"F2 Đổi tên", L"F2 Rename"), UiText(L"F3 Tìm kiếm", L"F3 Search"),
        UiText(L"F4 Sửa", L"F4 Edit"), UiText(L"F5 Chép", L"F5 Copy"),
        UiText(L"F6 Di chuyển", L"F6 Move"), UiText(L"F7 Thư mục mới", L"F7 New folder"),
        UiText(L"F8 Xóa", L"F8 Delete"), UiText(L"F9 Dán", L"F9 Paste"),
        UiText(L"F10 Lịch sử", L"F10 History"), UiText(L"Alt+T Cây", L"Alt+T Tree")
    };
    for (size_t i = 0; i < g_hToolbarBtns.size() && i < _countof(toolbarLabels); ++i)
        SetWindowTextW(g_hToolbarBtns[i], toolbarLabels[i]);
    for (size_t i = 0; i < _countof(g_hFuncBtns); ++i)
        if (g_hFuncBtns[i]) SetWindowTextW(g_hFuncBtns[i], functionLabels[i]);
    const wchar_t* columnLabels[] = {
        UiText(L"Tên tệp", L"Name"), UiText(L"Loại", L"Type"),
        UiText(L"Kích thước", L"Size"), UiText(L"Ngày sửa đổi", L"Date modified")
    };
    for (auto& pane : g_panes) {
        if (!pane.hListView) continue;
        for (int i = 0; i < 4; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT;
            column.pszText = const_cast<LPWSTR>(columnLabels[i]);
            ListView_SetColumn(pane.hListView, i, &column);
        }
    }
    if (g_hHistoryLabel)
        SetWindowTextW(g_hHistoryLabel, UiText(L"Lịch sử thư mục", L"Folder history"));
    SetWindowTextW(g_hMainWnd, UiText(L"xFile - Trình quản lý & đọc tệp tin gọn nhẹ",
        L"xFile - Lightweight file manager and viewer"));

    HMENU oldMenu = GetMenu(g_hMainWnd);
    HMENU newMenu = CreateMainMenu();
    SetMenu(g_hMainWnd, newMenu);
    if (g_hMenuBrush) SetMenuBackgroundRecursive(newMenu);
    if (oldMenu) {
        FreeMenuDrawData(oldMenu);
        DestroyMenu(oldMenu);
    }
    DrawMenuBar(g_hMainWnd);
    RefreshHistoryList();
    UpdateStatusBar();
    for (int i = 0; i < 2; ++i) UpdatePreview(i);
    InvalidateRect(g_hMainWnd, nullptr, TRUE);
}

// ============================================================================
// Tiện ích định dạng chuỗi & Đường dẫn
// ============================================================================
std::wstring ToLower(const std::wstring& s) {
    std::wstring res = s;
    for (wchar_t& c : res) c = static_cast<wchar_t>(std::towlower(c));
    return res;
}

bool PathsEqual(const std::wstring& left, const std::wstring& right) {
    return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_EQUAL;
}

bool ContainsIgnoreCaseOrdinal(const std::wstring& text, const std::wstring& query) {
    if (query.empty()) return true;
    if (query.size() > text.size()) return false;
    for (size_t offset = 0; offset <= text.size() - query.size(); ++offset) {
        if (CompareStringOrdinal(text.c_str() + offset, static_cast<int>(query.size()),
            query.c_str(), static_cast<int>(query.size()), TRUE) == CSTR_EQUAL)
            return true;
    }
    return false;
}

std::wstring EnsureTrailingSlash(const std::wstring& path) {
    if (path.empty()) return path;
    if (path.back() != L'\\' && path.back() != L'/') return path + L"\\";
    return path;
}

std::wstring RemoveTrailingSlash(const std::wstring& path) {
    std::wstring p = path;
    while (p.size() > 3 && (p.back() == L'\\' || p.back() == L'/')) {
        p.pop_back();
    }
    return p;
}

std::wstring ParentDirectory(const std::wstring& path) {
    const std::wstring trimmed = RemoveTrailingSlash(path);
    const size_t slash = trimmed.find_last_of(L'\\');
    if (slash == std::wstring::npos) return std::wstring();
    return trimmed.substr(0, slash + 1);
}

std::wstring FileNameOf(const std::wstring& path) {
    const std::wstring trimmed = RemoveTrailingSlash(path);
    const size_t slash = trimmed.find_last_of(L'\\');
    if (slash == std::wstring::npos) return trimmed;
    return trimmed.substr(slash + 1);
}

bool PathExists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool ResolveSettingsFilePath(std::wstring& directory, std::wstring& filePath) {
    wchar_t localAppData[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, localAppData)))
        return false;

    directory = std::wstring(localAppData) + L"\\xFile";
    filePath = directory + L"\\settings.ini";
    return true;
}

std::wstring ReadSetting(const wchar_t* section, const wchar_t* key) {
    std::vector<wchar_t> value(32768);
    const DWORD length = GetPrivateProfileStringW(section, key, L"", value.data(),
        static_cast<DWORD>(value.size()), g_settingsFilePath.c_str());
    return std::wstring(value.data(), length);
}

bool WriteSetting(const wchar_t* section, const wchar_t* key, const std::wstring& value) {
    SetLastError(ERROR_SUCCESS);
    return WritePrivateProfileStringW(section, key, value.c_str(), g_settingsFilePath.c_str()) != FALSE;
}

bool IsDirectoryPath(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring GetSettingsSaveError(const std::wstring& operation);
bool EnsureUnicodeSettingsFile(const std::wstring& filePath, std::wstring& error);

void LoadAppSettings() {
    std::wstring settingsDirectory;
    if (!ResolveSettingsFilePath(settingsDirectory, g_settingsFilePath)) {
        g_startupRestoreWarning = UiText(
            L"Không thể xác định thư mục lưu cài đặt. Lịch sử sẽ không được khôi phục.",
            L"Could not locate the settings folder. Folder history will not be restored.");
        return;
    }

    const DWORD settingsAttributes = GetFileAttributesW(g_settingsFilePath.c_str());
    if (settingsAttributes == INVALID_FILE_ATTRIBUTES) return;
    if (settingsAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        g_startupRestoreWarning = UiText(
            L"Đường dẫn lưu cài đặt đang là thư mục, không thể khôi phục lịch sử.",
            L"The settings path is a directory; folder history cannot be restored.");
        return;
    }
    if (!EnsureUnicodeSettingsFile(g_settingsFilePath, g_startupRestoreWarning)) return;

    const int savedViewMode = GetPrivateProfileIntW(L"Settings", L"ViewMode", LV_VIEW_DETAILS,
        g_settingsFilePath.c_str());
    if (savedViewMode == LV_VIEW_DETAILS || savedViewMode == LV_VIEW_LIST || savedViewMode == LV_VIEW_ICON)
        g_viewMode = savedViewMode;
    g_english = GetPrivateProfileIntW(L"Settings", L"English", 1, g_settingsFilePath.c_str()) != 0;

    constexpr UINT maxSavedHistoryEntries = 1000;
    for (int paneIdx = 0; paneIdx < 2; ++paneIdx) {
        PaneState& pane = g_panes[paneIdx];
        const std::wstring section = L"Pane" + std::to_wstring(paneIdx);
        const UINT historyCount = (std::min)(GetPrivateProfileIntW(section.c_str(), L"HistoryCount", 0,
            g_settingsFilePath.c_str()), maxSavedHistoryEntries);
        pane.history.clear();
        for (UINT i = 0; i < historyCount; ++i) {
            const std::wstring key = L"History" + std::to_wstring(i);
            const std::wstring path = ReadSetting(section.c_str(), key.c_str());
            if (!path.empty()) pane.history.push_back(EnsureTrailingSlash(path));
        }

        const UINT savedHistoryIndex = GetPrivateProfileIntW(section.c_str(), L"HistoryIndex", 0,
            g_settingsFilePath.c_str());
        pane.historyIndex = pane.history.empty() ? 0 :
            (std::min)(static_cast<size_t>(savedHistoryIndex), pane.history.size() - 1);
        pane.currentDir = EnsureTrailingSlash(ReadSetting(section.c_str(), L"Current"));
        if (pane.currentDir.empty() && !pane.history.empty())
            pane.currentDir = pane.history[pane.historyIndex];
        if (pane.currentDir.empty()) continue;

        if (!IsDirectoryPath(pane.currentDir)) {
            if (!g_startupRestoreWarning.empty()) g_startupRestoreWarning += L"\r\n";
            g_startupRestoreWarning += std::wstring(UiText(
                L"Không thể khôi phục thư mục: ", L"Could not restore folder: ")) + pane.currentDir;
            pane.currentDir.clear();
            continue;
        }

        const auto current = std::find_if(pane.history.begin(), pane.history.end(),
            [&](const std::wstring& path) { return PathsEqual(path, pane.currentDir); });
        if (current != pane.history.end()) {
            pane.historyIndex = static_cast<size_t>(current - pane.history.begin());
        } else {
            pane.history.push_back(pane.currentDir);
            pane.historyIndex = pane.history.size() - 1;
        }
    }
}

std::wstring GetSettingsSaveError(const std::wstring& operation) {
    const DWORD error = GetLastError();
    return operation + (error == ERROR_SUCCESS
        ? L" (Windows did not provide an error code)."
        : L" (Windows error " + std::to_wstring(error) + L").");
}

bool EnsureUnicodeSettingsFile(const std::wstring& filePath, std::wstring& error) {
    DWORD attributes = GetFileAttributesW(filePath.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES &&
        (GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND)) {
        HANDLE file = CreateFileW(filePath.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
            CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS || GetLastError() == ERROR_ALREADY_EXISTS)
                return EnsureUnicodeSettingsFile(filePath, error);
            error = GetSettingsSaveError(L"Could not create the Unicode xFile settings file");
            return false;
        }
        const BYTE bom[] = { 0xFF, 0xFE };
        DWORD written = 0;
        const BOOL writeOk = WriteFile(file, bom, sizeof(bom), &written, nullptr);
        DWORD writeError = ERROR_SUCCESS;
        if (!writeOk) writeError = GetLastError();
        else if (written != static_cast<DWORD>(sizeof(bom))) writeError = ERROR_WRITE_FAULT;
        const BOOL closeOk = CloseHandle(file);
        if (writeError != ERROR_SUCCESS || !closeOk) {
            if (writeError == ERROR_SUCCESS) writeError = GetLastError();
            DeleteFileW(filePath.c_str());
            SetLastError(writeError == ERROR_SUCCESS ? ERROR_WRITE_FAULT : writeError);
            error = GetSettingsSaveError(L"Could not initialize the Unicode xFile settings file");
            return false;
        }
        return true;
    }
    if (attributes == INVALID_FILE_ATTRIBUTES) {
        error = GetSettingsSaveError(L"Could not inspect the xFile settings file");
        return false;
    }
    if (attributes & FILE_ATTRIBUTE_DIRECTORY) {
        SetLastError(ERROR_DIRECTORY);
        error = GetSettingsSaveError(L"The xFile settings path is a directory");
        return false;
    }

    HANDLE file = CreateFileW(filePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = GetSettingsSaveError(L"Could not read the xFile settings file");
        return false;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(file, &fileSize)) {
        const DWORD sizeError = GetLastError();
        CloseHandle(file);
        SetLastError(sizeError);
        error = GetSettingsSaveError(L"The xFile settings file is too large or could not be inspected");
        return false;
    }
    if (fileSize.QuadPart < 0 || fileSize.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(file);
        SetLastError(ERROR_FILE_TOO_LARGE);
        error = GetSettingsSaveError(L"The xFile settings file is too large or could not be inspected");
        return false;
    }

    std::vector<BYTE> bytes(static_cast<size_t>(fileSize.QuadPart));
    size_t bytesRead = 0;
    while (bytesRead < bytes.size()) {
        DWORD chunkRead = 0;
        const DWORD chunkSize = static_cast<DWORD>((std::min)(bytes.size() - bytesRead,
            static_cast<size_t>((std::numeric_limits<DWORD>::max)())));
        if (!ReadFile(file, bytes.data() + bytesRead, chunkSize, &chunkRead, nullptr)) {
            const DWORD readError = GetLastError();
            CloseHandle(file);
            SetLastError(readError);
            error = GetSettingsSaveError(L"Could not read the xFile settings file");
            return false;
        }
        if (chunkRead == 0) {
            CloseHandle(file);
            SetLastError(ERROR_READ_FAULT);
            error = GetSettingsSaveError(L"Could not read the xFile settings file");
            return false;
        }
        bytesRead += chunkRead;
    }
    CloseHandle(file);

    if (bytes.size() >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        if ((bytes.size() - 2) % sizeof(wchar_t) != 0) {
            SetLastError(ERROR_INVALID_DATA);
            error = GetSettingsSaveError(L"The xFile settings file contains invalid UTF-16 data");
            return false;
        }
        return true;
    }

    const bool hasUtf8Bom = bytes.size() >= 3 &&
        bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF;
    const UINT codePage = hasUtf8Bom ? CP_UTF8 : CP_ACP;
    const size_t offset = hasUtf8Bom ? 3 : 0;
    if (bytes.size() - offset > static_cast<size_t>((std::numeric_limits<int>::max)())) {
        SetLastError(ERROR_FILE_TOO_LARGE);
        error = GetSettingsSaveError(L"The xFile settings file is too large to convert");
        return false;
    }
    const int inputLength = static_cast<int>(bytes.size() - offset);
    const int charCount = inputLength == 0 ? 0 : MultiByteToWideChar(codePage,
        hasUtf8Bom ? MB_ERR_INVALID_CHARS : 0,
        reinterpret_cast<const char*>(bytes.data() + offset), inputLength, nullptr, 0);
    if (inputLength != 0 && charCount == 0) {
        error = GetSettingsSaveError(L"Could not decode the xFile settings file");
        return false;
    }
    std::wstring text(static_cast<size_t>(charCount), L'\0');
    if (charCount > 0 && !MultiByteToWideChar(codePage, hasUtf8Bom ? MB_ERR_INVALID_CHARS : 0,
        reinterpret_cast<const char*>(bytes.data() + offset), inputLength, text.data(), charCount)) {
        error = GetSettingsSaveError(L"Could not decode the xFile settings file");
        return false;
    }

    std::vector<BYTE> unicodeBytes;
    unicodeBytes.reserve((text.size() + 1) * sizeof(wchar_t));
    unicodeBytes.push_back(0xFF);
    unicodeBytes.push_back(0xFE);
    for (wchar_t ch : text) {
        unicodeBytes.push_back(static_cast<BYTE>(ch & 0xFF));
        unicodeBytes.push_back(static_cast<BYTE>((ch >> 8) & 0xFF));
    }

    const std::wstring tempPath = filePath + L".unicode.tmp." +
        std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64());
    HANDLE tempFile = CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (tempFile == INVALID_HANDLE_VALUE) {
        error = GetSettingsSaveError(L"Could not create a temporary Unicode settings file");
        return false;
    }

    DWORD written = 0;
    const BOOL writeOk = WriteFile(tempFile, unicodeBytes.data(),
        static_cast<DWORD>(unicodeBytes.size()), &written, nullptr);
    DWORD writeError = ERROR_SUCCESS;
    if (!writeOk) writeError = GetLastError();
    else if (static_cast<size_t>(written) != unicodeBytes.size()) writeError = ERROR_WRITE_FAULT;
    else if (!FlushFileBuffers(tempFile)) writeError = GetLastError();
    const BOOL closeOk = CloseHandle(tempFile);
    if (writeError != ERROR_SUCCESS || !closeOk) {
        if (writeError == ERROR_SUCCESS) writeError = GetLastError();
        DeleteFileW(tempPath.c_str());
        SetLastError(writeError == ERROR_SUCCESS ? ERROR_WRITE_FAULT : writeError);
        error = GetSettingsSaveError(L"Could not write the Unicode xFile settings file");
        return false;
    }
    if (!MoveFileExW(tempPath.c_str(), filePath.c_str(),
        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = GetSettingsSaveError(L"Could not replace the xFile settings file with its Unicode version");
        DeleteFileW(tempPath.c_str());
        return false;
    }
    return true;
}

bool SaveAppSettings(std::wstring& error) {
    std::wstring settingsDirectory;
    if (!ResolveSettingsFilePath(settingsDirectory, g_settingsFilePath)) {
        error = L"Could not locate Local AppData.";
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    if (!CreateDirectoryW(settingsDirectory.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) {
        error = GetSettingsSaveError(L"Could not create the xFile settings folder");
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    if (!IsDirectoryPath(settingsDirectory)) {
        error = GetSettingsSaveError(L"The xFile settings path is not a directory");
        return false;
    }
    if (!EnsureUnicodeSettingsFile(g_settingsFilePath, error)) return false;

    if (!WriteSetting(L"Settings", L"ViewMode", std::to_wstring(g_viewMode))) {
        error = GetSettingsSaveError(L"Could not write Settings.ViewMode");
        return false;
    }
    if (!WriteSetting(L"Settings", L"English", g_english ? L"1" : L"0")) {
        error = GetSettingsSaveError(L"Could not write Settings.English");
        return false;
    }

    constexpr size_t maxSavedHistoryEntries = 1000;
    for (int paneIdx = 0; paneIdx < 2; ++paneIdx) {
        const PaneState& pane = g_panes[paneIdx];
        const std::wstring section = L"Pane" + std::to_wstring(paneIdx);
        const size_t count = (std::min)(pane.history.size(), maxSavedHistoryEntries);
        size_t first = 0;
        if (pane.history.size() > count) {
            first = pane.historyIndex > count / 2 ? pane.historyIndex - count / 2 : 0;
            first = (std::min)(first, pane.history.size() - count);
        }
        const size_t savedIndex = pane.history.empty() ? 0 : pane.historyIndex - first;

        if (!WriteSetting(section.c_str(), L"Current", pane.currentDir) ||
            !WriteSetting(section.c_str(), L"HistoryCount", std::to_wstring(count)) ||
            !WriteSetting(section.c_str(), L"HistoryIndex", std::to_wstring(savedIndex))) {
            error = GetSettingsSaveError(L"Could not write the current folder or history index for " + section);
            return false;
        }

        for (size_t i = 0; i < count; ++i) {
            const std::wstring key = L"History" + std::to_wstring(i);
            if (!WriteSetting(section.c_str(), key.c_str(), pane.history[first + i])) {
                error = GetSettingsSaveError(L"Could not write " + section + L"." + key);
                return false;
            }
        }
    }
    // The profile API returns FALSE for a successful cache flush.
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, nullptr);
    return true;
}

bool SetListViewMode(int viewMode) {
    if (viewMode != LV_VIEW_DETAILS && viewMode != LV_VIEW_LIST && viewMode != LV_VIEW_ICON) return false;

    int updatedPanes = 0;
    for (; updatedPanes < 2; ++updatedPanes) {
        HWND listView = g_panes[updatedPanes].hListView;
        if (static_cast<int>(ListView_GetView(listView)) == viewMode) continue;
        if (!ListView_SetView(listView, viewMode) &&
            static_cast<int>(ListView_GetView(listView)) != viewMode) {
            for (int paneIdx = 0; paneIdx < updatedPanes; ++paneIdx)
                ListView_SetView(g_panes[paneIdx].hListView, g_viewMode);
            MessageBoxW(g_hMainWnd, UiText(L"Không thể đổi kiểu hiển thị.", L"Could not change the view mode."),
                UiText(L"Lỗi", L"Error"), MB_ICONERROR);
            return false;
        }
    }

    g_viewMode = viewMode;
    UINT commandId = ID_VIEW_DETAILS;
    if (viewMode == LV_VIEW_LIST) commandId = ID_VIEW_LIST;
    else if (viewMode == LV_VIEW_ICON) commandId = ID_VIEW_GRID;
    CheckMenuRadioItem(GetMenu(g_hMainWnd), ID_VIEW_DETAILS, ID_VIEW_GRID, commandId, MF_BYCOMMAND);
    return true;
}

std::wstring FormatSize(uint64_t bytes) {
    const wchar_t* units[] = { L"B", L"KB", L"MB", L"GB", L"TB" };
    int unitIdx = 0;
    double val = static_cast<double>(bytes);
    while (val >= 1024.0 && unitIdx < 4) {
        val /= 1024.0;
        ++unitIdx;
    }
    wchar_t buf[64];
    if (unitIdx == 0) swprintf_s(buf, L"%llu B", bytes);
    else swprintf_s(buf, L"%.1f %s", val, units[unitIdx]);
    return buf;
}

std::wstring FormatFileTime(const FILETIME& ft) {
    FILETIME localFt;
    SYSTEMTIME st;
    if (!FileTimeToLocalFileTime(&ft, &localFt) || !FileTimeToSystemTime(&localFt, &st)) {
        return L"";
    }
    wchar_t buf[64];
    swprintf_s(buf, L"%02d/%02d/%04d %02d:%02d", st.wDay, st.wMonth, st.wYear, st.wHour, st.wMinute);
    return buf;
}

int GetCachedIconIndex(const FileEntry& entry, const std::wstring& fullDir) {
    if (entry.cachedIconIndex != -1) return entry.cachedIconIndex;

    if (entry.isParentLink || entry.isDirectory) {
        auto it = g_extIconCache.find(L"<DIR>");
        if (it != g_extIconCache.end()) return it->second;
        SHFILEINFOW sfi{};
        SHGetFileInfoW(L"folder", FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
            SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES);
        g_extIconCache[L"<DIR>"] = sfi.iIcon;
        return sfi.iIcon;
    }

    std::wstring extLower = ToLower(entry.ext);
    bool isUniqueIcon = (extLower == L"exe" || extLower == L"ico" || extLower == L"lnk");
    if (!isUniqueIcon) {
        auto it = g_extIconCache.find(extLower);
        if (it != g_extIconCache.end()) return it->second;
    }

    SHFILEINFOW sfi{};
    std::wstring target = isUniqueIcon ? (EnsureTrailingSlash(fullDir) + entry.name) : (L"file." + extLower);
    DWORD flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON | (isUniqueIcon ? 0 : SHGFI_USEFILEATTRIBUTES);
    if (SHGetFileInfoW(target.c_str(), FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi), flags)) {
        if (!isUniqueIcon) g_extIconCache[extLower] = sfi.iIcon;
        return sfi.iIcon;
    }
    return 0;
}

// ============================================================================
// Tải danh sách tệp vào Virtual ListView
// ============================================================================
void SortPaneEntries(PaneState& pane) {
    std::sort(pane.entries.begin(), pane.entries.end(), [&](const FileEntry& a, const FileEntry& b) {
        if (a.isParentLink != b.isParentLink) return a.isParentLink;
        if (a.isDirectory != b.isDirectory) return a.isDirectory;

        int cmp = 0;
        switch (pane.sortColumn) {
        case 0: cmp = CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) - 2; break;
        case 1: cmp = CompareStringOrdinal(a.ext.c_str(), -1, b.ext.c_str(), -1, TRUE) - 2; break;
        case 2: cmp = (a.size < b.size) ? -1 : (a.size > b.size ? 1 : 0); break;
        case 3: cmp = CompareFileTime(&a.lastWriteTime, &b.lastWriteTime); break;
        }
        return pane.sortAscending ? (cmp < 0) : (cmp > 0);
    });
}

void UpdateStatusBar() {
    PaneState& p = g_panes[g_activePane];
    int selCount = ListView_GetSelectedCount(p.hListView);
    uint64_t selBytes = 0;
    int idx = -1;
    while ((idx = ListView_GetNextItem(p.hListView, idx, LVNI_SELECTED)) != -1) {
        if (idx >= 0 && idx < static_cast<int>(p.entries.size()) && !p.entries[idx].isDirectory) {
            selBytes += p.entries[idx].size;
        }
    }

    ULARGE_INTEGER freeBytes{}, totalBytes{};
    GetDiskFreeSpaceExW(p.currentDir.c_str(), &freeBytes, &totalBytes, nullptr);

    wchar_t status[512];
    if (g_english) {
        swprintf_s(status, L" [%s]  |  Selected: %d item(s) (%s)  |  Total: %zu item(s)  |  Free: %s / %s",
            g_activePane == 0 ? L"Left pane" : L"Right pane",
            selCount, FormatSize(selBytes).c_str(), p.entries.size(),
            FormatSize(freeBytes.QuadPart).c_str(), FormatSize(totalBytes.QuadPart).c_str());
    } else {
        swprintf_s(status, L" [%s]  |  Đã chọn: %d mục (%s)  |  Tổng: %zu mục  |  Trống: %s / %s",
            g_activePane == 0 ? L"Khung Trái" : L"Khung Phải",
            selCount, FormatSize(selBytes).c_str(), p.entries.size(),
            FormatSize(freeBytes.QuadPart).c_str(), FormatSize(totalBytes.QuadPart).c_str());
    }
    if (!g_copyBuffer.empty()) {
        wchar_t copyStatus[128]{};
        if (g_copyIsCut) {
            if (g_english)
                swprintf_s(copyStatus, L"  |  Ctrl+V to move %zu item(s)", g_copyBuffer.size());
            else
                swprintf_s(copyStatus, L"  |  Ctrl+V để di chuyển %zu mục", g_copyBuffer.size());
        } else if (g_english) {
            swprintf_s(copyStatus, L"  |  F9/Ctrl+V to paste %zu item(s)", g_copyBuffer.size());
        } else {
            swprintf_s(copyStatus, L"  |  F9/Ctrl+V để dán %zu mục", g_copyBuffer.size());
        }
        wcscat_s(status, _countof(status), copyStatus);
    }
    SetWindowTextW(g_hStatusBar, status);
}

void SyncTreeToPath(const std::wstring& targetPath);
void UpdatePreview(int paneIdx);

void RefreshPaneOwnerData(PaneState& pane) {
    HWND list = pane.hListView;
    if (!list) return;

    const int count = static_cast<int>(pane.entries.size());
    ListView_SetItemCountEx(list, count, LVSICF_NOSCROLL);
    ListView_SetItemState(list, -1, 0, LVIS_FOCUSED | LVIS_SELECTED);

    if (count > 0) {
        ListView_SetItemState(list, 0, LVIS_FOCUSED | LVIS_SELECTED,
            LVIS_FOCUSED | LVIS_SELECTED);
        ListView_EnsureVisible(list, 0, FALSE);
    }

    RedrawWindow(list, nullptr, nullptr,
        RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE | RDW_ALLCHILDREN);
}

void LoadDirectory(int paneIdx, const std::wstring& rawPath, bool syncTree = true, bool addHistory = true) {
    PaneState& pane = g_panes[paneIdx];
    std::wstring dir = EnsureTrailingSlash(rawPath);

    WIN32_FIND_DATAW fd{};
    std::wstring searchPattern = dir + L"*";
    HANDLE hFind = FindFirstFileExW(searchPattern.c_str(), FindExInfoBasic, &fd,
        FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
    if (hFind == INVALID_HANDLE_VALUE) {
        MessageBeep(MB_ICONWARNING);
        return;
    }

    if (addHistory) {
        if (pane.history.empty()) {
            pane.history.push_back(dir);
            pane.historyIndex = 0;
        } else if (!PathsEqual(pane.history[pane.historyIndex], dir)) {
            pane.history.erase(pane.history.begin() + pane.historyIndex + 1, pane.history.end());
            pane.history.push_back(dir);
            pane.historyIndex = pane.history.size() - 1;
        }
        RefreshHistoryList();
    }

    pane.currentDir = dir;
    pane.entries.clear();

    // Thêm mục [..] nếu không phải thư mục gốc ổ đĩa (ví dụ C:\)
    if (dir.size() > 3) {
        FileEntry parent;
        parent.name = L"..";
        parent.isDirectory = true;
        parent.isParentLink = true;
        pane.entries.push_back(std::move(parent));
    }

    do {
        if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;

        FileEntry entry;
        entry.name = fd.cFileName;
        entry.attributes = fd.dwFileAttributes;
        entry.isDirectory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        entry.lastWriteTime = fd.ftLastWriteTime;

        if (!entry.isDirectory) {
            entry.size = (static_cast<uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
            size_t dotPos = entry.name.find_last_of(L'.');
            if (dotPos != std::wstring::npos && dotPos > 0) {
                entry.ext = entry.name.substr(dotPos + 1);
            }
        }
        pane.entries.push_back(std::move(entry));
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);

    SortPaneEntries(pane);
    SetWindowTextW(pane.hPathEdit, pane.currentDir.c_str());
    RefreshPaneOwnerData(pane);

    if (paneIdx == g_activePane) {
        UpdateStatusBar();
        if (syncTree && g_showTree) {
            SyncTreeToPath(pane.currentDir);
        }
    }
    UpdatePreview(paneIdx);
}

void UpdatePreview(int paneIdx) {
    if (paneIdx < 0 || paneIdx >= 2 || !g_showPreview ||
        !g_hPreviewText[paneIdx] || !IsWindow(g_hPreviewText[paneIdx])) return;

    PaneState& pane = g_panes[paneIdx];
    HWND previewLabel = g_hPreviewLabel[paneIdx];
    HWND previewText = g_hPreviewText[paneIdx];
    int item = ListView_GetNextItem(pane.hListView, -1, LVNI_FOCUSED);
    if (item < 0 || item >= static_cast<int>(pane.entries.size())) {
        SetWindowTextW(previewLabel, UiText(L"Xem trước tệp", L"File preview"));
        SetWindowTextW(previewText, UiText(L"Chọn một tệp để xem trước.", L"Select a file to preview."));
        return;
    }

    const FileEntry& entry = pane.entries[item];
    if (entry.isDirectory) {
        std::wstring label = std::wstring(UiText(L"Thư mục: ", L"Folder: ")) + entry.name;
        SetWindowTextW(previewLabel, label.c_str());
        SetWindowTextW(previewText, UiText(L"Nhấn đúp để mở thư mục.", L"Double-click to open the folder."));
        return;
    }

    const std::wstring path = pane.currentDir + entry.name;
    std::wstring label = std::wstring(UiText(L"Tệp: ", L"File: ")) + path;
    SetWindowTextW(previewLabel, label.c_str());

    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        SetWindowTextW(previewText, UiText(L"Không thể đọc tệp này.", L"Cannot read this file."));
        return;
    }

    constexpr DWORD previewLimit = 64 * 1024;
    BYTE bytes[previewLimit + 2]{};
    DWORD bytesRead = 0;
    const BOOL readOk = ReadFile(hFile, bytes, previewLimit, &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!readOk) {
        SetWindowTextW(previewText, UiText(L"Lỗi khi đọc nội dung tệp.", L"Error reading file contents."));
        return;
    }

    std::wstring text;
    if (bytesRead >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE) {
        const DWORD charCount = (bytesRead - 2) / sizeof(wchar_t);
        text.resize(charCount);
        for (DWORD i = 0; i < charCount; ++i) {
            text[i] = static_cast<wchar_t>(bytes[2 + i * 2] | (static_cast<unsigned int>(bytes[3 + i * 2]) << 8));
        }
    } else {
        DWORD offset = (bytesRead >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF) ? 3 : 0;
        int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
            reinterpret_cast<const char*>(bytes + offset), static_cast<int>(bytesRead - offset), nullptr, 0);
        UINT codePage = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        if (length == 0 && bytesRead > offset) {
            codePage = CP_ACP;
            flags = 0;
            length = MultiByteToWideChar(codePage, flags,
                reinterpret_cast<const char*>(bytes + offset), static_cast<int>(bytesRead - offset), nullptr, 0);
        }
        if (length > 0) {
            text.resize(length);
            MultiByteToWideChar(codePage, flags, reinterpret_cast<const char*>(bytes + offset),
                static_cast<int>(bytesRead - offset), text.data(), length);
        }
    }

    if (text.empty() && bytesRead > 0) {
        std::wstring hex;
        const DWORD count = (std::min<DWORD>)(bytesRead, 256);
        for (DWORD i = 0; i < count; ++i) {
            wchar_t byteText[4]{};
            swprintf_s(byteText, L"%02X ", bytes[i]);
            hex += byteText;
            if ((i + 1) % 16 == 0) hex += L"\r\n";
        }
        text = std::wstring(UiText(L"[Nội dung nhị phân - 256 byte đầu]\r\n",
            L"[Binary data - first 256 bytes]\r\n")) + hex;
    }
    if (bytesRead == previewLimit)
        text += UiText(L"\r\n\r\n[Chỉ hiển thị tối đa 64 KB đầu tiên]",
            L"\r\n\r\n[Showing only the first 64 KB]");
    SetWindowTextW(previewText, text.empty() ? UiText(L"[Tệp rỗng]", L"[Empty file]") : text.c_str());
}

void RefreshHistoryList() {
    if (!g_hHistoryList || !IsWindow(g_hHistoryList)) return;
    SendMessageW(g_hHistoryList, WM_SETREDRAW, FALSE, 0);
    SendMessageW(g_hHistoryList, LB_RESETCONTENT, 0, 0);
    const PaneState& pane = g_panes[g_activePane];
    for (const auto& path : pane.history)
        SendMessageW(g_hHistoryList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(path.c_str()));
    if (!pane.history.empty())
        SendMessageW(g_hHistoryList, LB_SETCURSEL, pane.historyIndex, 0);
    SendMessageW(g_hHistoryList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hHistoryList, nullptr, TRUE);
}

void NavigateToHistorySelection() {
    if (!g_hHistoryList) return;
    const LRESULT selected = SendMessageW(g_hHistoryList, LB_GETCURSEL, 0, 0);
    PaneState& pane = g_panes[g_activePane];
    if (selected == LB_ERR || static_cast<size_t>(selected) >= pane.history.size()) return;
    pane.historyIndex = static_cast<size_t>(selected);
    LoadDirectory(g_activePane, pane.history[pane.historyIndex], true, false);
    RefreshHistoryList();
}

// ============================================================================
// Cây thư mục (Lazy Loading TreeView)
// ============================================================================
struct TreeNodeData {
    std::wstring fullPath;
    bool childrenLoaded = false;
    bool isThisPc = false;
};

bool HasSubDirectories(const std::wstring& dir) {
    WIN32_FIND_DATAW fd{};
    std::wstring pattern = EnsureTrailingSlash(dir) + L"*";
    HANDLE hFind = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd,
        FindExSearchLimitToDirectories, nullptr, 0);
    if (hFind == INVALID_HANDLE_VALUE) return false;
    bool found = false;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
            wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0 &&
            !(fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)) {
            found = true;
            break;
        }
    } while (FindNextFileW(hFind, &fd));
    FindClose(hFind);
    return found;
}

HTREEITEM InsertTreeNode(HTREEITEM hParent, const std::wstring& label, const std::wstring& fullPath,
    bool checkChildren, bool isThisPc = false) {
    SHFILEINFOW sfi{};
    const std::wstring iconPath = isThisPc
        ? L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}" : fullPath;
    SHGetFileInfoW(iconPath.c_str(), isThisPc ? 0 : FILE_ATTRIBUTE_DIRECTORY, &sfi, sizeof(sfi),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON);

    auto* data = new TreeNodeData{ isThisPc ? L"" : EnsureTrailingSlash(fullPath), false, isThisPc };

    TVINSERTSTRUCTW tvis{};
    tvis.hParent = hParent;
    tvis.hInsertAfter = TVI_LAST;
    tvis.item.mask = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE | TVIF_PARAM | TVIF_CHILDREN;
    tvis.item.pszText = const_cast<LPWSTR>(label.c_str());
    tvis.item.iImage = sfi.iIcon;
    tvis.item.iSelectedImage = sfi.iIcon;
    tvis.item.lParam = reinterpret_cast<LPARAM>(data);
    tvis.item.cChildren = (isThisPc || (checkChildren && HasSubDirectories(fullPath))) ? 1 : 0;

    return TreeView_InsertItem(g_hTreeView, &tvis);
}

void PopulateTreeChildren(HTREEITEM hParent) {
    TVITEMW tvi{};
    tvi.mask = TVIF_PARAM;
    tvi.hItem = hParent;
    if (!TreeView_GetItem(g_hTreeView, &tvi) || !tvi.lParam) return;

    auto* data = reinterpret_cast<TreeNodeData*>(tvi.lParam);
    if (data->childrenLoaded) return;
    data->childrenLoaded = true;

    if (data->isThisPc) {
        const DWORD drives = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(drives & (1u << i))) continue;
            wchar_t root[] = { static_cast<wchar_t>(L'A' + i), L':', L'\\', L'\0' };
            wchar_t volumeName[MAX_PATH] = {};
            GetVolumeInformationW(root, volumeName, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0);
            const std::wstring label = volumeName[0]
                ? std::wstring(volumeName) + L" (" + root[0] + L":)"
                : std::wstring(L"Local Disk (") + root[0] + L":)";
            InsertTreeNode(hParent, label, root, true);
        }
        return;
    }

    std::vector<std::wstring> subDirs;
    WIN32_FIND_DATAW fd{};
    std::wstring pattern = data->fullPath + L"*";
    HANDLE hFind = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd,
        FindExSearchLimitToDirectories, nullptr, 0);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                wcscmp(fd.cFileName, L".") != 0 && wcscmp(fd.cFileName, L"..") != 0 &&
                !(fd.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)) {
                subDirs.emplace_back(fd.cFileName);
            }
        } while (FindNextFileW(hFind, &fd));
        FindClose(hFind);
    }

    std::sort(subDirs.begin(), subDirs.end(), [](const std::wstring& a, const std::wstring& b) {
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) < 2;
    });

    for (const auto& name : subDirs) {
        InsertTreeNode(hParent, name, data->fullPath + name, true);
    }
}

void InitFolderTree() {
    TreeView_DeleteAllItems(g_hTreeView);
    InsertTreeNode(TVI_ROOT, L"This PC", L"", false, true);
}

void SyncTreeToPath(const std::wstring& targetPath) {
    const std::wstring cleanTarget = RemoveTrailingSlash(targetPath);
    HTREEITEM hItem = TreeView_GetRoot(g_hTreeView);

    while (hItem) {
        TVITEMW tvi{};
        tvi.mask = TVIF_PARAM;
        tvi.hItem = hItem;
        if (TreeView_GetItem(g_hTreeView, &tvi) && tvi.lParam) {
            auto* data = reinterpret_cast<TreeNodeData*>(tvi.lParam);
            if (data->isThisPc) {
                PopulateTreeChildren(hItem);
                TreeView_Expand(g_hTreeView, hItem, TVE_EXPAND);
                hItem = TreeView_GetChild(g_hTreeView, hItem);
                continue;
            }
            const std::wstring nodePath = RemoveTrailingSlash(data->fullPath);

            if (PathsEqual(cleanTarget, nodePath)) {
                TreeView_SelectItem(g_hTreeView, hItem);
                TreeView_SelectSetFirstVisible(g_hTreeView, hItem);
                TreeView_EnsureVisible(g_hTreeView, hItem);
                return;
            }
            if (cleanTarget.size() > nodePath.size() &&
                CompareStringOrdinal(cleanTarget.c_str(), static_cast<int>(nodePath.size()),
                    nodePath.c_str(), static_cast<int>(nodePath.size()), TRUE) == CSTR_EQUAL &&
                (nodePath.size() == 3 || cleanTarget[nodePath.size()] == L'\\')) {
                PopulateTreeChildren(hItem);
                TreeView_Expand(g_hTreeView, hItem, TVE_EXPAND);
                hItem = TreeView_GetChild(g_hTreeView, hItem);
                continue;
            }
        }
        hItem = TreeView_GetNextSibling(g_hTreeView, hItem);
    }
}

// ============================================================================
// Hộp thoại nhập liệu đơn giản (Dùng cho F2 Đổi tên & F7 Tạo thư mục)
// ============================================================================
bool PromptInputText(const wchar_t* title, const wchar_t* prompt, std::wstring& inOutText) {
    struct DialogState {
        std::wstring text;
        bool accepted = false;
        bool done = false;
    } state{ inOutText, false, false };

    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"#32770", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        0, 0, 420, 155, g_hMainWnd, nullptr, g_hInst, nullptr);
    SetWindowSubclass(hDlg, PromptDialogProc, 1, 0);

    RECT rcMain{};
    GetWindowRect(g_hMainWnd, &rcMain);
    SetWindowPos(hDlg, nullptr, rcMain.left + (rcMain.right - rcMain.left - 420) / 2,
        rcMain.top + (rcMain.bottom - rcMain.top - 155) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);

    HWND hLabel = CreateWindowW(L"STATIC", prompt, WS_CHILD | WS_VISIBLE, 16, 14, 380, 20, hDlg, nullptr, g_hInst, nullptr);
    HWND hEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", inOutText.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 16, 40, 380, 26, hDlg, nullptr, g_hInst, nullptr);
    HWND hOk = CreateWindowW(L"BUTTON", UiText(L"Đồng ý", L"OK"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        216, 80, 85, 28, hDlg, reinterpret_cast<HMENU>(IDOK), g_hInst, nullptr);
    HWND hCancel = CreateWindowW(L"BUTTON", UiText(L"Hủy", L"Cancel"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        311, 80, 85, 28, hDlg, reinterpret_cast<HMENU>(IDCANCEL), g_hInst, nullptr);

    SendMessageW(hLabel, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
    SendMessageW(hEdit, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
    SendMessageW(hOk, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
    SendMessageW(hCancel, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);

    SetFocus(hEdit);
    SendMessageW(hEdit, EM_SETSEL, 0, -1);
    EnableWindow(g_hMainWnd, FALSE);

    MSG msg{};
    while (!state.done && GetMessageW(&msg, nullptr, 0, 0)) {
        if (!IsWindow(hDlg)) break;
        if (msg.hwnd == hDlg || IsChild(hDlg, msg.hwnd)) {
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
                wchar_t buf[MAX_PATH] = {};
                GetWindowTextW(hEdit, buf, MAX_PATH);
                state.text = buf;
                state.accepted = true;
                state.done = true;
                continue;
            }
            if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                state.done = true;
                continue;
            }
            if (msg.message == WM_LBUTTONUP && (msg.hwnd == hOk || msg.hwnd == hCancel)) {
                if (msg.hwnd == hOk) {
                    wchar_t buf[MAX_PATH] = {};
                    GetWindowTextW(hEdit, buf, MAX_PATH);
                    state.text = buf;
                    state.accepted = true;
                }
                state.done = true;
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    EnableWindow(g_hMainWnd, TRUE);
    if (IsWindow(hDlg)) DestroyWindow(hDlg);
    SetForegroundWindow(g_hMainWnd);

    if (state.accepted && !state.text.empty()) {
        inOutText = state.text;
        return true;
    }
    return false;
}

// ============================================================================
// Thao tác File
// ============================================================================
std::vector<std::wstring> GetSelectedPaths(int paneIdx) {
    PaneState& p = g_panes[paneIdx];
    std::vector<std::wstring> paths;
    int idx = -1;
    while ((idx = ListView_GetNextItem(p.hListView, idx, LVNI_SELECTED)) != -1) {
        if (idx >= 0 && idx < static_cast<int>(p.entries.size()) && !p.entries[idx].isParentLink) {
            paths.push_back(p.currentDir + p.entries[idx].name);
        }
    }
    return paths;
}

void ExecuteFileOperation(UINT func, const std::vector<std::wstring>& sources, const std::wstring& destDir, FILEOP_FLAGS extraFlags = 0) {
    if (sources.empty()) return;
    std::wstring doubleNullSrc;
    for (const auto& s : sources) {
        doubleNullSrc += s;
        doubleNullSrc.push_back(L'\0');
    }
    doubleNullSrc.push_back(L'\0');

    std::wstring doubleNullDst = destDir;
    doubleNullDst.push_back(L'\0');
    doubleNullDst.push_back(L'\0');

    SHFILEOPSTRUCTW op{};
    op.hwnd = g_hMainWnd;
    op.wFunc = func;
    op.pFrom = doubleNullSrc.c_str();
    op.pTo = destDir.empty() ? nullptr : doubleNullDst.c_str();
    op.fFlags = FOF_ALLOWUNDO | extraFlags;

    const int result = SHFileOperationW(&op);
    if (result == 0 && !op.fAnyOperationsAborted) {
        LoadDirectory(0, g_panes[0].currentDir, false);
        LoadDirectory(1, g_panes[1].currentDir, false);
    } else if (result != 0) {
        wchar_t message[160]{};
        swprintf_s(message, UiText(L"Không thể hoàn tất thao tác tệp (mã %d).", L"File operation failed (error %d)."), result);
        MessageBoxW(g_hMainWnd, message, UiText(L"Lỗi thao tác tệp", L"File operation error"), MB_ICONERROR);
    }
}

int FocusedPaneIndex() {
    if (GetFocus() == g_panes[0].hListView) return 0;
    if (GetFocus() == g_panes[1].hListView) return 1;
    return -1;
}

// Đưa danh sách tệp/thư mục vào Clipboard theo định dạng CF_HDROP (dùng được với Explorer và ứng dụng khác)
bool SetClipboardFileDrop(const std::vector<std::wstring>& paths, DWORD preferredEffect = DROPEFFECT_COPY) {
    if (paths.empty()) return false;
    size_t charCount = 1;
    for (const auto& path : paths) charCount += path.size() + 1;
    const SIZE_T bytes = sizeof(DROPFILES) + charCount * sizeof(wchar_t);
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes);
    if (!data) return false;
    auto* drop = static_cast<DROPFILES*>(GlobalLock(data));
    if (!drop) {
        GlobalFree(data);
        return false;
    }
    drop->pFiles = sizeof(DROPFILES);
    drop->fWide = TRUE;
    auto* output = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(drop) + sizeof(DROPFILES));
    for (const auto& path : paths) {
        memcpy(output, path.c_str(), (path.size() + 1) * sizeof(wchar_t));
        output += path.size() + 1;
    }
    *output = L'\0';
    GlobalUnlock(data);

    if (!OpenClipboard(g_hMainWnd)) {
        GlobalFree(data);
        return false;
    }
    EmptyClipboard();
    const bool stored = SetClipboardData(CF_HDROP, data) != nullptr;
    if (!stored) GlobalFree(data);
    const UINT preferredFormat = RegisterClipboardFormatW(L"Preferred DropEffect");
    if (preferredFormat) {
        HGLOBAL effectData = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
        if (effectData) {
            auto* effect = static_cast<DWORD*>(GlobalLock(effectData));
            if (effect) {
                *effect = preferredEffect;
                GlobalUnlock(effectData);
                if (!SetClipboardData(preferredFormat, effectData)) GlobalFree(effectData);
            } else {
                GlobalFree(effectData);
            }
        }
    }
    CloseClipboard();
    return stored;
}

DWORD GetClipboardPreferredDropEffect() {
    DWORD effect = DROPEFFECT_COPY;
    const UINT format = RegisterClipboardFormatW(L"Preferred DropEffect");
    if (!format || !IsClipboardFormatAvailable(format) || !OpenClipboard(g_hMainWnd))
        return effect;
    if (HANDLE handle = GetClipboardData(format)) {
        if (const auto* value = static_cast<DWORD*>(GlobalLock(handle))) {
            effect = *value;
            GlobalUnlock(handle);
        }
    }
    CloseClipboard();
    return effect;
}

bool HasPasteableClipboard() {
    return !g_copyBuffer.empty() || IsClipboardFormatAvailable(CF_HDROP) != 0;
}

std::vector<std::wstring> GetClipboardFileDrop() {
    std::vector<std::wstring> paths;
    if (!IsClipboardFormatAvailable(CF_HDROP) || !OpenClipboard(g_hMainWnd)) return paths;
    if (HANDLE handle = GetClipboardData(CF_HDROP)) {
        const HDROP drop = static_cast<HDROP>(handle);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            const UINT length = DragQueryFileW(drop, i, nullptr, 0);
            std::wstring path(length + 1, L'\0');
            DragQueryFileW(drop, i, path.data(), length + 1);
            path.resize(length);
            if (!path.empty()) paths.push_back(std::move(path));
        }
    }
    CloseClipboard();
    return paths;
}

// Tạo tên mới cho bản sao khi dán tại chỗ: "ten - Copy.ext", "ten - Copy (2).ext"...
std::wstring MakeInPlaceCopyName(const std::wstring& destDir, const std::wstring& fileName, bool isDirectory) {
    const std::wstring copyTag = L" - Copy";
    std::wstring stem = fileName;
    std::wstring extension;
    if (!isDirectory) {
        const size_t dot = fileName.find_last_of(L'.');
        if (dot != std::wstring::npos && dot > 0) {
            stem = fileName.substr(0, dot);
            extension = fileName.substr(dot);
        }
    }
    const std::wstring prefix = EnsureTrailingSlash(destDir) + stem + copyTag;
    std::wstring candidate = prefix + extension;
    for (int attempt = 2; PathExists(candidate); ++attempt)
        candidate = prefix + L" (" + std::to_wstring(attempt) + L")" + extension;
    return candidate;
}

bool CopyItemToNewPath(const std::wstring& source, const std::wstring& target) {
    std::wstring from = source;
    from.push_back(L'\0');
    from.push_back(L'\0');
    std::wstring to = target;
    to.push_back(L'\0');
    to.push_back(L'\0');
    SHFILEOPSTRUCTW op{};
    op.hwnd = g_hMainWnd;
    op.wFunc = FO_COPY;
    op.pFrom = from.c_str();
    op.pTo = to.c_str();
    op.fFlags = FOF_NOCONFIRMMKDIR;
    const int result = SHFileOperationW(&op);
    return result == 0 && !op.fAnyOperationsAborted;
}

void CopySelectionToCopyBuffer(int paneIdx, bool cut) {
    std::vector<std::wstring> paths = GetSelectedPaths(paneIdx);
    if (paths.empty()) return;
    g_copyBuffer = std::move(paths);
    g_copyIsCut = cut;
    SetClipboardFileDrop(g_copyBuffer, cut ? DROPEFFECT_MOVE : DROPEFFECT_COPY);
    UpdateStatusBar();
}

void CopyPathToCopyBuffer(const std::wstring& path, bool cut) {
    if (path.empty() || !PathExists(path)) return;
    g_copyBuffer.assign(1, path);
    g_copyIsCut = cut;
    SetClipboardFileDrop(g_copyBuffer, cut ? DROPEFFECT_MOVE : DROPEFFECT_COPY);
    UpdateStatusBar();
}

void PasteIntoDirectory(const std::wstring& targetDir) {
    std::vector<std::wstring> sources = g_copyBuffer;
    if (sources.empty()) {
        sources = GetClipboardFileDrop();
        g_copyIsCut = GetClipboardPreferredDropEffect() == DROPEFFECT_MOVE;
    }
    if (sources.empty()) {
        MessageBoxW(g_hMainWnd, UiText(L"Chưa có mục nào để dán. Hãy chọn mục và nhấn Ctrl+C (hoặc F5) trước.",
            L"Nothing to paste. Select items and press Ctrl+C (or F5) first."),
            UiText(L"Không có mục để dán", L"Nothing to paste"), MB_ICONINFORMATION);
        return;
    }

    const std::wstring destDir = EnsureTrailingSlash(targetDir);
    std::vector<std::wstring> toFolder;
    std::vector<std::wstring> inPlace;
    for (const auto& source : sources) {
        if (!PathExists(source)) continue;
        const bool sameFolder = PathsEqual(RemoveTrailingSlash(ParentDirectory(source)),
            RemoveTrailingSlash(destDir));
        if (sameFolder && g_copyIsCut) continue; // cắt rồi dán lại đúng chỗ: không cần làm gì
        if (sameFolder) inPlace.push_back(source);
        else toFolder.push_back(source);
    }

    if (!toFolder.empty())
        ExecuteFileOperation(g_copyIsCut ? FO_MOVE : FO_COPY, toFolder, destDir);

    if (!inPlace.empty()) {
        int copied = 0;
        int failed = 0;
        for (const auto& source : inPlace) {
            const std::wstring target = MakeInPlaceCopyName(destDir, FileNameOf(source), IsDirectoryPath(source));
            if (CopyItemToNewPath(source, target)) ++copied;
            else ++failed;
        }
        LoadDirectory(0, g_panes[0].currentDir, false, false);
        LoadDirectory(1, g_panes[1].currentDir, false, false);
        if (failed > 0) {
            wchar_t message[192]{};
            if (g_english)
                swprintf_s(message, L"Copied %d item(s) in place; could not copy %d item(s).", copied, failed);
            else
                swprintf_s(message, L"Đã tạo bản sao cho %d mục; không thể sao chép %d mục.", copied, failed);
            MessageBoxW(g_hMainWnd, message, UiText(L"Sao chép tại chỗ", L"Copy in place"), MB_ICONWARNING);
        }
    }

    if (g_copyIsCut) {
        g_copyBuffer.clear();
        g_copyIsCut = false;
    }
    UpdateStatusBar();
}

void PasteIntoPane(int paneIdx) {
    PasteIntoDirectory(g_panes[paneIdx].currentDir);
    UpdatePreview(paneIdx);
}

class HDropFormatEnumerator final : public IEnumFORMATETC {
public:
    explicit HDropFormatEnumerator(std::vector<CLIPFORMAT> formats = { CF_HDROP })
        : formats_(std::move(formats)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IEnumFORMATETC) {
            *object = static_cast<IEnumFORMATETC*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG refs = InterlockedDecrement(&refs_);
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE Next(ULONG count, FORMATETC* formats, ULONG* fetched) override {
        if (!formats || (count != 1 && !fetched)) return E_POINTER;
        ULONG written = 0;
        while (written < count && position_ < formats_.size()) {
            formats[written] = FORMATETC{ formats_[position_], nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
            ++position_;
            ++written;
        }
        if (fetched) *fetched = written;
        return written == count ? S_OK : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Skip(ULONG count) override {
        position_ = (std::min)(position_ + count, static_cast<ULONG>(formats_.size()));
        return position_ < formats_.size() ? S_OK : S_FALSE;
    }
    HRESULT STDMETHODCALLTYPE Reset() override {
        position_ = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Clone(IEnumFORMATETC** clone) override {
        if (!clone) return E_POINTER;
        *clone = new HDropFormatEnumerator(formats_);
        return *clone ? S_OK : E_OUTOFMEMORY;
    }
private:
    LONG refs_ = 1;
    ULONG position_ = 0;
    std::vector<CLIPFORMAT> formats_;
};

class HDropDataObject final : public IDataObject {
public:
    HDropDataObject(std::vector<std::wstring> paths, DWORD preferredEffect)
        : paths_(std::move(paths)), preferredEffect_(preferredEffect) {}

    static CLIPFORMAT PreferredDropEffectFormat() {
        static const CLIPFORMAT format = static_cast<CLIPFORMAT>(RegisterClipboardFormatW(L"Preferred DropEffect"));
        return format;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IDataObject) {
            *object = static_cast<IDataObject*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG refs = InterlockedDecrement(&refs_);
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* format, STGMEDIUM* medium) override {
        if (!medium) return E_POINTER;
        if (!Supports(format)) return DV_E_FORMATETC;
        if (format->cfFormat == PreferredDropEffectFormat()) {
            HGLOBAL effectData = GlobalAlloc(GHND, sizeof(DWORD));
            if (!effectData) return E_OUTOFMEMORY;
            auto* effect = static_cast<DWORD*>(GlobalLock(effectData));
            if (!effect) {
                GlobalFree(effectData);
                return E_OUTOFMEMORY;
            }
            *effect = preferredEffect_;
            GlobalUnlock(effectData);
            medium->tymed = TYMED_HGLOBAL;
            medium->hGlobal = effectData;
            medium->pUnkForRelease = nullptr;
            return S_OK;
        }
        size_t charCount = 1;
        for (const auto& path : paths_) charCount += path.size() + 1;
        const SIZE_T bytes = sizeof(DROPFILES) + charCount * sizeof(wchar_t);
        HGLOBAL data = GlobalAlloc(GHND, bytes);
        if (!data) return E_OUTOFMEMORY;
        auto* drop = static_cast<DROPFILES*>(GlobalLock(data));
        if (!drop) {
            GlobalFree(data);
            return E_OUTOFMEMORY;
        }
        drop->pFiles = sizeof(DROPFILES);
        drop->fWide = TRUE;
        auto* output = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(drop) + sizeof(DROPFILES));
        for (const auto& path : paths_) {
            memcpy(output, path.c_str(), (path.size() + 1) * sizeof(wchar_t));
            output += path.size() + 1;
        }
        *output = L'\0';
        GlobalUnlock(data);
        medium->tymed = TYMED_HGLOBAL;
        medium->hGlobal = data;
        medium->pUnkForRelease = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* format) override {
        return Supports(format) ? S_OK : DV_E_FORMATETC;
    }
    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out) override {
        if (out) out->ptd = nullptr;
        return E_NOTIMPL;
    }
    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction, IEnumFORMATETC** formats) override {
        if (!formats) return E_POINTER;
        *formats = nullptr;
        if (direction != DATADIR_GET) return E_NOTIMPL;
        std::vector<CLIPFORMAT> supportedFormats{ CF_HDROP };
        if (const CLIPFORMAT preferred = PreferredDropEffectFormat()) supportedFormats.push_back(preferred);
        *formats = new HDropFormatEnumerator(std::move(supportedFormats));
        return *formats ? S_OK : E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }

private:
    bool Supports(const FORMATETC* format) const {
        if (!format || format->dwAspect != DVASPECT_CONTENT || format->lindex != -1 ||
            !(format->tymed & TYMED_HGLOBAL)) return false;
        return format->cfFormat == CF_HDROP || format->cfFormat == PreferredDropEffectFormat();
    }
    LONG refs_ = 1;
    std::vector<std::wstring> paths_;
    DWORD preferredEffect_ = DROPEFFECT_COPY;
};

class FileDragSource final : public IDropSource {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IDropSource) {
            *object = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG refs = InterlockedDecrement(&refs_);
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escapePressed, DWORD keyState) override {
        if (escapePressed) return DRAGDROP_S_CANCEL;
        if (!(keyState & MK_LBUTTON)) return DRAGDROP_S_DROP;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
private:
    LONG refs_ = 1;
};

// Đưa danh sách đường dẫn từ IDataObject (định dạng CF_HDROP)
std::vector<std::wstring> ReadHDropPaths(IDataObject* data) {
    std::vector<std::wstring> paths;
    if (!data) return paths;
    FORMATETC format{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM medium{};
    if (FAILED(data->GetData(&format, &medium))) return paths;
    HDROP drop = static_cast<HDROP>(medium.hGlobal);
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    for (UINT i = 0; i < count; ++i) {
        const UINT length = DragQueryFileW(drop, i, nullptr, 0);
        std::wstring path(length + 1, L'\0');
        DragQueryFileW(drop, i, path.data(), length + 1);
        path.resize(length);
        if (!path.empty()) paths.push_back(std::move(path));
    }
    ReleaseStgMedium(&medium);
    return paths;
}

// Đích thả trùng thư mục cha của mục, hoặc nằm trong chính thư mục nguồn: không làm gì
bool IsSameDropLocation(const std::wstring& source, const std::wstring& destDir) {
    const std::wstring src = RemoveTrailingSlash(source);
    const std::wstring dest = RemoveTrailingSlash(destDir);
    if (PathsEqual(RemoveTrailingSlash(ParentDirectory(src)), dest)) return true;
    if (dest.size() > src.size() && PathsEqual(dest.substr(0, src.size()), src)) {
        const wchar_t next = dest[src.size()];
        if (next == L'\\' || next == L'/') return true;
    }
    return false;
}

std::wstring DropTargetDirectory(HWND target, POINTL point) {
    if (target == g_hTreeView) {
        POINT client{ point.x, point.y };
        ScreenToClient(target, &client);
        TVHITTESTINFO hit{};
        hit.pt = client;
        HTREEITEM item = TreeView_HitTest(target, &hit);
        TVITEMW info{};
        info.mask = TVIF_PARAM;
        info.hItem = item;
        if (!item || !TreeView_GetItem(target, &info) || !info.lParam) return {};
        return reinterpret_cast<TreeNodeData*>(info.lParam)->fullPath;
    }
    int paneIndex = g_activePane;
    if (target == g_panes[0].hListView) paneIndex = 0;
    else if (target == g_panes[1].hListView) paneIndex = 1;
    else if (target == g_hMainWnd) {
        POINT client{ point.x, point.y };
        ScreenToClient(g_hMainWnd, &client);
        RECT left{}, right{};
        GetWindowRect(g_panes[0].hListView, &left);
        GetWindowRect(g_panes[1].hListView, &right);
        MapWindowPoints(HWND_DESKTOP, g_hMainWnd, reinterpret_cast<LPPOINT>(&left), 2);
        MapWindowPoints(HWND_DESKTOP, g_hMainWnd, reinterpret_cast<LPPOINT>(&right), 2);
        const int boundary = (left.right + right.left) / 2;
        paneIndex = client.x < boundary ? 0 : 1;
    }
    if (target == g_panes[paneIndex].hListView) {
        // Thả lên một thư mục trong danh sách thì chép vào chính thư mục đó
        POINT client{ point.x, point.y };
        ScreenToClient(target, &client);
        LVHITTESTINFO hit{};
        hit.pt = client;
        const int item = ListView_HitTest(target, &hit);
        const PaneState& pane = g_panes[paneIndex];
        if (item >= 0 && item < static_cast<int>(pane.entries.size()) && pane.entries[item].isDirectory) {
            if (pane.entries[item].isParentLink)
                return ParentDirectory(pane.currentDir);
            return EnsureTrailingSlash(pane.currentDir + pane.entries[item].name);
        }
    }
    return g_panes[paneIndex].currentDir;
}

class FileDropTarget final : public IDropTarget {
public:
    explicit FileDropTarget(HWND target) : target_(target) {}
    ~FileDropTarget() { ClearTreeHighlight(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** object) override {
        if (!object) return E_POINTER;
        if (iid == IID_IUnknown || iid == IID_IDropTarget) {
            *object = static_cast<IDropTarget*>(this);
            AddRef();
            return S_OK;
        }
        *object = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG refs = InterlockedDecrement(&refs_);
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data, DWORD, POINTL, DWORD* effect) override {
        FORMATETC format{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        canAccept_ = data && data->QueryGetData(&format) == S_OK;
        sourcePaths_.clear();
        if (canAccept_) sourcePaths_ = ReadHDropPaths(data);
        if (!canAccept_ && effect) *effect = DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD keys, POINTL point, DWORD* effect) override {
        if (!effect) return E_POINTER;
        const std::wstring destination = DropTargetDirectory(target_, point);
        if (!canAccept_ || destination.empty() || !HasValidDropSource(destination)) {
            ClearTreeHighlight();
            *effect = DROPEFFECT_NONE;
            return S_OK;
        }
        UpdateTreeHighlight(point);
        const DWORD desired = DefaultDropEffect(keys);
        if (*effect & desired) *effect = desired;
        else if (*effect & DROPEFFECT_COPY) *effect = DROPEFFECT_COPY;
        else if (*effect & DROPEFFECT_MOVE) *effect = DROPEFFECT_MOVE;
        else *effect = DROPEFFECT_NONE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        canAccept_ = false;
        ClearTreeHighlight();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data, DWORD keys, POINTL point, DWORD* effect) override {
        if (!effect) return E_POINTER;
        if (!canAccept_) {
            *effect = DROPEFFECT_NONE;
            return S_OK;
        }
        FORMATETC format{ CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
        STGMEDIUM medium{};
        if (FAILED(data->GetData(&format, &medium))) {
            *effect = DROPEFFECT_NONE;
            return S_OK;
        }
        HDROP drop = static_cast<HDROP>(medium.hGlobal);
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        std::vector<std::wstring> paths;
        for (UINT i = 0; i < count; ++i) {
            const UINT length = DragQueryFileW(drop, i, nullptr, 0);
            std::wstring path(length + 1, L'\0');
            DragQueryFileW(drop, i, path.data(), length + 1);
            path.resize(length);
            paths.push_back(std::move(path));
        }
        ReleaseStgMedium(&medium);
        const std::wstring destination = DropTargetDirectory(target_, point);
        if (paths.empty() || destination.empty()) {
            *effect = DROPEFFECT_NONE;
            return S_OK;
        }
        // Bỏ qua mục đã nằm đúng thư mục đích hoặc thư mục cha của chính nó (tránh lỗi 1223)
        std::vector<std::wstring> items;
        for (const auto& path : paths)
            if (!IsSameDropLocation(path, destination)) items.push_back(path);
        if (items.empty()) {
            *effect = DROPEFFECT_NONE;
            canAccept_ = false;
            ClearTreeHighlight();
            return S_OK;
        }
        const DWORD allowedEffects = *effect;
        DWORD selectedEffect = DefaultDropEffect(keys);
        if (!(allowedEffects & selectedEffect))
            selectedEffect = (allowedEffects & DROPEFFECT_COPY) ? DROPEFFECT_COPY : DROPEFFECT_MOVE;
        if (!(allowedEffects & selectedEffect)) {
            *effect = DROPEFFECT_NONE;
            return S_OK;
        }
        ExecuteFileOperation(selectedEffect == DROPEFFECT_MOVE ? FO_MOVE : FO_COPY, items, destination);
        *effect = selectedEffect;
        canAccept_ = false;
        ClearTreeHighlight();
        return S_OK;
    }
private:
    // Kéo trong cùng khung danh sách (cùng thư mục cha) mặc định là di chuyển;
    // kéo sang Cây, khung khác hoặc cửa sổ khác mặc định là sao chép.
    DWORD DefaultDropEffect(DWORD keys) const {
        if (keys & MK_SHIFT) return DROPEFFECT_MOVE;
        if (keys & MK_CONTROL) return DROPEFFECT_COPY;
        if (g_dragSourcePane >= 0 && target_ == g_panes[g_dragSourcePane].hListView)
            return DROPEFFECT_MOVE;
        return DROPEFFECT_COPY;
    }
    bool HasValidDropSource(const std::wstring& destination) const {
        if (sourcePaths_.empty()) return true;
        for (const auto& path : sourcePaths_)
            if (!IsSameDropLocation(path, destination)) return true;
        return false;
    }
    // Tô sáng thư mục đích khi kéo lên cây thư mục (giống Explorer)
    void ClearTreeHighlight() {
        if (highlightTree_ && highlightItem_ && IsWindow(highlightTree_)) {
            TVITEMW set{};
            set.mask = TVIF_STATE;
            set.hItem = highlightItem_;
            set.stateMask = TVIS_DROPHILITED;
            set.state = 0;
            TreeView_SetItem(highlightTree_, &set);
        }
        highlightTree_ = nullptr;
        highlightItem_ = nullptr;
    }
    void UpdateTreeHighlight(POINTL point) {
        HTREEITEM item = nullptr;
        if (target_ == g_hTreeView) {
            POINT client{ point.x, point.y };
            ScreenToClient(target_, &client);
            TVHITTESTINFO hit{};
            hit.pt = client;
            item = TreeView_HitTest(target_, &hit);
            TVITEMW info{};
            info.mask = TVIF_PARAM;
            info.hItem = item;
            if (!item || !TreeView_GetItem(target_, &info) || !info.lParam) item = nullptr;
        }
        if (item == highlightItem_ && (highlightTree_ == nullptr || highlightTree_ == target_)) return;
        ClearTreeHighlight();
        if (item) {
            TVITEMW set{};
            set.mask = TVIF_STATE;
            set.hItem = item;
            set.stateMask = TVIS_DROPHILITED;
            set.state = TVIS_DROPHILITED;
            TreeView_SetItem(target_, &set);
            highlightTree_ = target_;
            highlightItem_ = item;
        }
    }
    LONG refs_ = 1;
    HWND target_ = nullptr;
    bool canAccept_ = false;
    std::vector<std::wstring> sourcePaths_;
    HWND highlightTree_ = nullptr;
    HTREEITEM highlightItem_ = nullptr;
};

void RegisterDropTargets() {
    const HWND targets[] = { g_hMainWnd, g_panes[0].hListView, g_panes[1].hListView, g_hTreeView };
    for (HWND target : targets) {
        auto* dropTarget = new FileDropTarget(target);
        HRESULT result = RegisterDragDrop(target, dropTarget);
        dropTarget->Release();
        if (FAILED(result)) {
            wchar_t message[128]{};
            swprintf_s(message, UiText(L"Không thể bật kéo thả (mã %08X).", L"Could not enable drag and drop (error %08X)."),
                static_cast<unsigned int>(result));
            MessageBoxW(g_hMainWnd, message, UiText(L"Lỗi kéo thả", L"Drag-and-drop error"), MB_ICONWARNING);
        }
    }
}

void RevokeDropTargets() {
    const HWND targets[] = { g_hMainWnd, g_panes[0].hListView, g_panes[1].hListView, g_hTreeView };
    for (HWND target : targets)
        if (target && IsWindow(target)) RevokeDragDrop(target);
}

void NavigateBack(int paneIdx);
void NavigateUp(int paneIdx);
void SearchInPane(int paneIdx);
void RenameSelectedItems(int paneIdx);
void ActivateItem(int paneIdx, int itemIdx);

void RenameFocusedItem(int paneIdx) {
    PaneState& pane = g_panes[paneIdx];
    int sel = ListView_GetNextItem(pane.hListView, -1, LVNI_FOCUSED);
    if (sel < 0 || sel >= static_cast<int>(pane.entries.size()) || pane.entries[sel].isParentLink) return;

    std::wstring newName = pane.entries[sel].name;
    if (!PromptInputText(UiText(L"Đổi tên", L"Rename"), UiText(L"Nhập tên mới:", L"Enter a new name:"), newName)) return;
    const std::wstring oldPath = pane.currentDir + pane.entries[sel].name;
    const std::wstring newPath = pane.currentDir + newName;
    if (!MoveFileW(oldPath.c_str(), newPath.c_str())) {
        MessageBoxW(g_hMainWnd, UiText(L"Không thể đổi tên mục này.", L"Cannot rename this item."),
            UiText(L"Lỗi", L"Error"), MB_ICONERROR);
        return;
    }
    LoadDirectory(paneIdx, pane.currentDir, false);
}

void CreateNewFileInPane(int paneIdx) {
    PaneState& pane = g_panes[paneIdx];
    std::wstring fileName = UiText(L"Tệp mới.txt", L"New file.txt");
    if (!PromptInputText(UiText(L"Tạo tệp mới", L"Create new file"),
        UiText(L"Nhập tên tệp:", L"File name:"), fileName)) return;
    const std::wstring path = EnsureTrailingSlash(pane.currentDir) + fileName;
    if (PathExists(path)) {
        MessageBoxW(g_hMainWnd, UiText(L"Tệp hoặc thư mục này đã tồn tại.",
            L"That file or folder already exists."),
            UiText(L"Lỗi", L"Error"), MB_ICONERROR);
        return;
    }
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        wchar_t message[160]{};
        swprintf_s(message, UiText(L"Không thể tạo tệp (mã %lu).",
            L"Could not create the file (error %lu)."), GetLastError());
        MessageBoxW(g_hMainWnd, message, UiText(L"Lỗi", L"Error"), MB_ICONERROR);
        return;
    }
    CloseHandle(file);
    LoadDirectory(paneIdx, pane.currentDir, false);
}

void HandleCommand(int cmdId) {
    int srcIdx = g_activePane;
    int dstIdx = 1 - g_activePane;
    PaneState& src = g_panes[srcIdx];
    PaneState& dst = g_panes[dstIdx];

    if (cmdId >= ID_DRIVE_BASE && cmdId < ID_DRIVE_BASE + 26) {
        wchar_t root[] = { static_cast<wchar_t>(L'A' + cmdId - ID_DRIVE_BASE), L':', L'\\', L'\0' };
        LoadDirectory(srcIdx, root);
        return;
    }

    switch (cmdId) {
    case ID_BTN_F2:
        RenameFocusedItem(srcIdx);
        break;
    case ID_BTN_F3:
        SearchInPane(srcIdx);
        break;
    case ID_BTN_F4: { // Mở bằng trình mặc định
        int sel = ListView_GetNextItem(src.hListView, -1, LVNI_FOCUSED);
        if (sel >= 0 && sel < static_cast<int>(src.entries.size()) && !src.entries[sel].isParentLink) {
            std::wstring path = src.currentDir + src.entries[sel].name;
            ShellExecuteW(g_hMainWnd, L"open", path.c_str(), nullptr, src.currentDir.c_str(), SW_SHOWNORMAL);
        }
        break;
    }
    case ID_BTN_F5: { // Đưa mục đã chọn vào danh sách chờ dán (và vào Clipboard)
        if (GetSelectedPaths(srcIdx).empty()) {
            MessageBoxW(g_hMainWnd, UiText(L"Hãy chọn tệp hoặc thư mục trước khi nhấn F5.",
                L"Select files or folders before pressing F5."),
                UiText(L"Chưa chọn mục", L"No items selected"), MB_ICONINFORMATION);
        } else {
            CopySelectionToCopyBuffer(srcIdx, false);
        }
        break;
    }
    case ID_BTN_F9:
        PasteIntoPane(srcIdx);
        break;
    case ID_BTN_F6: { // Move sang khung đối diện hoặc Shift+F6 Đổi tên
        if (GetKeyState(VK_SHIFT) & 0x8000) {
            RenameFocusedItem(srcIdx);
        } else {
            auto items = GetSelectedPaths(srcIdx);
            ExecuteFileOperation(FO_MOVE, items, dst.currentDir);
        }
        break;
    }
    case ID_BTN_F7: { // Tạo thư mục mới
        std::wstring folderName = UiText(L"Thư mục mới", L"New Folder");
        if (PromptInputText(UiText(L"Tạo thư mục mới (F7)", L"Create new folder (F7)"),
            UiText(L"Tên thư mục:", L"Folder name:"), folderName)) {
            std::wstring newDir = src.currentDir + folderName;
            if (CreateDirectoryW(newDir.c_str(), nullptr)) {
                LoadDirectory(srcIdx, src.currentDir, true);
            } else {
                MessageBoxW(g_hMainWnd, UiText(L"Không thể tạo thư mục (có thể đã tồn tại).",
                    L"Cannot create folder (it may already exist)."), UiText(L"Lỗi", L"Error"), MB_ICONERROR);
            }
        }
        break;
    }
    case ID_BTN_F8: { // Xóa file
        auto items = GetSelectedPaths(srcIdx);
        FILEOP_FLAGS flags = (GetKeyState(VK_SHIFT) & 0x8000) ? 0 : FOF_ALLOWUNDO;
        ExecuteFileOperation(FO_DELETE, items, L"", flags);
        break;
    }
    case ID_BTN_TREE: { // Bật/tắt Cây thư mục (Alt+T)
        g_showTree = !g_showTree;
        ShowWindow(g_hTreeView, g_showTree ? SW_SHOW : SW_HIDE);
        CheckMenuItem(GetMenu(g_hMainWnd), ID_BTN_TREE, MF_BYCOMMAND | (g_showTree ? MF_CHECKED : MF_UNCHECKED));
        SendMessageW(g_hMainWnd, WM_SIZE, 0, 0);
        if (g_showTree) SyncTreeToPath(src.currentDir);
        break;
    }
    case ID_VIEW_HISTORY:
        g_showHistory = !g_showHistory;
        CheckMenuItem(GetMenu(g_hMainWnd), ID_VIEW_HISTORY,
            MF_BYCOMMAND | (g_showHistory ? MF_CHECKED : MF_UNCHECKED));
        SendMessageW(g_hMainWnd, WM_SIZE, 0, 0);
        break;
    case ID_VIEW_DETAILS:
        SetListViewMode(LV_VIEW_DETAILS);
        break;
    case ID_VIEW_LIST:
        SetListViewMode(LV_VIEW_LIST);
        break;
    case ID_VIEW_GRID:
        SetListViewMode(LV_VIEW_ICON);
        break;
    case ID_VIEW_PREVIEW:
        g_showPreview = !g_showPreview;
        CheckMenuItem(GetMenu(g_hMainWnd), ID_VIEW_PREVIEW,
            MF_BYCOMMAND | (g_showPreview ? MF_CHECKED : MF_UNCHECKED));
        SendMessageW(g_hMainWnd, WM_SIZE, 0, 0);
        for (int i = 0; i < 2; ++i) UpdatePreview(i);
        break;
    case ID_VIEW_DARK:
        g_darkMode = !g_darkMode;
        UpdateLocalizedControls();
        ApplyTheme();
        break;
    case ID_LANGUAGE_ENGLISH:
    case ID_LANGUAGE_VIETNAMESE:
        g_english = (cmdId == ID_LANGUAGE_ENGLISH);
        UpdateLocalizedControls();
        break;
    case ID_TOOL_BACK:
        NavigateBack(srcIdx);
        break;
    case ID_TOOL_UP:
        NavigateUp(srcIdx);
        break;
    case ID_TOOL_REFRESH:
        LoadDirectory(srcIdx, src.currentDir, false, false);
        break;
    case ID_TOOL_SEARCH:
        SearchInPane(srcIdx);
        break;
    case ID_TOOL_RENAME:
        RenameSelectedItems(srcIdx);
        break;
    case ID_TOOL_TERMINAL: {
        const std::wstring params = L"/K cd /d \"" + RemoveTrailingSlash(src.currentDir) + L"\"";
        HINSTANCE result = ShellExecuteW(g_hMainWnd, L"open", L"cmd.exe", params.c_str(),
            src.currentDir.c_str(), SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(result) <= 32) {
            MessageBoxW(g_hMainWnd, UiText(L"Không thể mở Terminal.", L"Cannot open Terminal."),
                UiText(L"Lỗi", L"Error"), MB_ICONERROR);
        }
        break;
    }
    case ID_CTX_OPEN: {
        int sel = ListView_GetNextItem(src.hListView, -1, LVNI_FOCUSED);
        ActivateItem(srcIdx, sel);
        break;
    }
    case ID_CTX_EDIT:
        HandleCommand(ID_BTN_F4);
        break;
    case ID_CTX_CUT:
        CopySelectionToCopyBuffer(srcIdx, true);
        break;
    case ID_CTX_COPY:
        ExecuteFileOperation(FO_COPY, GetSelectedPaths(srcIdx), dst.currentDir);
        break;
    case ID_CTX_MOVE:
        ExecuteFileOperation(FO_MOVE, GetSelectedPaths(srcIdx), dst.currentDir);
        break;
    case ID_CTX_RENAME:
        RenameFocusedItem(srcIdx);
        break;
    case ID_CTX_NEW_FILE:
        CreateNewFileInPane(srcIdx);
        break;
    case ID_CTX_NEW_FOLDER:
        HandleCommand(ID_BTN_F7);
        break;
    case ID_CTX_PASTE:
        PasteIntoPane(srcIdx);
        break;
    case ID_CTX_DELETE:
        HandleCommand(ID_BTN_F8);
        break;
    case ID_CTX_PROPERTIES: {
        const int sel = ListView_GetNextItem(src.hListView, -1, LVNI_FOCUSED);
        if (sel < 0 || sel >= static_cast<int>(src.entries.size())) break;
        const FileEntry& entry = src.entries[sel];
        if (entry.isParentLink) break;
        // "properties" không phải verb của ShellExecute; phải dùng ShellExecuteEx + SEE_MASK_INVOKEIDLIST
        const std::wstring path = src.currentDir + entry.name;
        SHELLEXECUTEINFOW exec{};
        exec.cbSize = sizeof(exec);
        exec.fMask = SEE_MASK_INVOKEIDLIST;
        exec.lpVerb = L"properties";
        exec.lpFile = path.c_str();
        exec.lpDirectory = src.currentDir.c_str();
        exec.nShow = SW_SHOWNORMAL;
        if (!ShellExecuteExW(&exec)) {
            wchar_t message[160]{};
            swprintf_s(message, UiText(L"Không thể mở hộp thoại thuộc tính (mã %lu).",
                L"Could not open the properties dialog (error %lu)."), GetLastError());
            MessageBoxW(g_hMainWnd, message, UiText(L"Lỗi", L"Error"), MB_ICONERROR);
        }
        break;
    }
    case ID_TREE_OPEN_ACTIVE:
    case ID_TREE_OPEN_LEFT:
    case ID_TREE_OPEN_RIGHT:
        break;
    case ID_MENU_EXIT:
        SendMessageW(g_hMainWnd, WM_CLOSE, 0, 0);
        break;
    case ID_MENU_ABOUT:
        MessageBoxW(g_hMainWnd,
            UiText(L"xFile - Trình quản lý tệp tin\r\nGiao diện Win32 native, hỗ trợ hai khung duyệt tệp.\r\nTác giả: hoana2007",
                L"xFile - File manager\r\nNative Win32 interface with dual-pane browsing.\r\nAuthor: hoana2007"),
            UiText(L"Giới thiệu xFile", L"About xFile"), MB_ICONINFORMATION);
        break;
    }
}

void ActivateItem(int paneIdx, int itemIdx) {
    PaneState& p = g_panes[paneIdx];
    if (itemIdx < 0 || itemIdx >= static_cast<int>(p.entries.size())) return;

    const FileEntry& entry = p.entries[itemIdx];
    if (entry.isParentLink) {
        std::wstring trimmed = RemoveTrailingSlash(p.currentDir);
        size_t slash = trimmed.find_last_of(L'\\');
        if (slash != std::wstring::npos) {
            LoadDirectory(paneIdx, trimmed.substr(0, slash + 1));
        }
    } else if (entry.isDirectory) {
        LoadDirectory(paneIdx, p.currentDir + entry.name);
    } else {
        std::wstring fullPath = p.currentDir + entry.name;
        ShellExecuteW(g_hMainWnd, L"open", fullPath.c_str(), nullptr, p.currentDir.c_str(), SW_SHOWNORMAL);
    }
}

void NavigateBack(int paneIdx) {
    PaneState& pane = g_panes[paneIdx];
    if (pane.historyIndex == 0 || pane.history.empty()) return;
    --pane.historyIndex;
    LoadDirectory(paneIdx, pane.history[pane.historyIndex], true, false);
    if (paneIdx == g_activePane) RefreshHistoryList();
}

void NavigateUp(int paneIdx) {
    PaneState& pane = g_panes[paneIdx];
    std::wstring trimmed = RemoveTrailingSlash(pane.currentDir);
    if (trimmed.size() <= 2) return;
    size_t slash = trimmed.find_last_of(L'\\');
    if (slash != std::wstring::npos) {
        LoadDirectory(paneIdx, trimmed.substr(0, slash + 1));
    }
}

void SearchInPane(int paneIdx) {
    std::wstring query;
    if (!PromptInputText(UiText(L"Tìm kiếm", L"Search"),
        UiText(L"Tên hoặc một phần tên tệp:", L"File name or part of a name:"), query)) return;
    PaneState& pane = g_panes[paneIdx];
    for (size_t i = 0; i < pane.entries.size(); ++i) {
        if (ContainsIgnoreCaseOrdinal(pane.entries[i].name, query)) {
            ListView_SetItemState(pane.hListView, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_SetItemState(pane.hListView, static_cast<int>(i), LVIS_SELECTED | LVIS_FOCUSED,
                LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(pane.hListView, static_cast<int>(i), FALSE);
            SetFocus(pane.hListView);
            return;
        }
    }
    MessageBoxW(g_hMainWnd, UiText(L"Không tìm thấy mục phù hợp trong thư mục hiện tại.",
        L"No matching item was found in the current folder."),
        UiText(L"Tìm kiếm", L"Search"), MB_ICONINFORMATION);
}

void RenameSelectedItems(int paneIdx) {
    PaneState& pane = g_panes[paneIdx];
    std::wstring findText;
    std::wstring replaceText;
    if (!PromptInputText(UiText(L"Đổi tên hàng loạt", L"Batch rename"),
        UiText(L"Chuỗi cần thay thế:", L"Text to find:"), findText) || findText.empty()) return;
    if (!PromptInputText(UiText(L"Đổi tên hàng loạt", L"Batch rename"),
        UiText(L"Thay bằng:", L"Replace with:"), replaceText)) return;

    int renamed = 0;
    int failed = 0;
    int item = -1;
    while ((item = ListView_GetNextItem(pane.hListView, item, LVNI_SELECTED)) != -1) {
        if (item < 0 || item >= static_cast<int>(pane.entries.size()) || pane.entries[item].isParentLink) continue;
        std::wstring newName = pane.entries[item].name;
        size_t pos = 0;
        bool changed = false;
        while ((pos = newName.find(findText, pos)) != std::wstring::npos) {
            newName.replace(pos, findText.size(), replaceText);
            pos += replaceText.size();
            changed = true;
        }
        if (!changed) continue;
        const std::wstring oldPath = pane.currentDir + pane.entries[item].name;
        const std::wstring newPath = pane.currentDir + newName;
        if (MoveFileW(oldPath.c_str(), newPath.c_str())) ++renamed;
        else ++failed;
    }
    LoadDirectory(paneIdx, pane.currentDir, false);
    if (failed > 0) {
        wchar_t message[160]{};
        swprintf_s(message, L"Đã đổi tên %d mục; không thể đổi tên %d mục.", renamed, failed);
        MessageBoxW(g_hMainWnd, message, L"Đổi tên hàng loạt", MB_ICONWARNING);
    }
}

void MakeMenuDark(HMENU menu, bool topLevel) {
    const int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; ++i) {
        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE | MIIM_SUBMENU;
        if (!GetMenuItemInfoW(menu, i, TRUE, &info)) continue;
        if (info.hSubMenu) MakeMenuDark(info.hSubMenu, false);

        wchar_t text[512]{};
        const int length = GetMenuStringW(menu, i, text, static_cast<int>(_countof(text)), MF_BYPOSITION);
        auto* drawData = new MenuDrawData{
            std::wstring(text, static_cast<size_t>(length)),
            (info.fType & MFT_SEPARATOR) != 0,
            topLevel,
            info.hSubMenu != nullptr
        };
        MENUITEMINFOW update{};
        update.cbSize = sizeof(update);
        update.fMask = MIIM_FTYPE | MIIM_DATA;
        update.fType = (info.fType & ~MFT_SEPARATOR) | MFT_OWNERDRAW;
        update.dwItemData = reinterpret_cast<ULONG_PTR>(drawData);
        if (!SetMenuItemInfoW(menu, i, TRUE, &update)) delete drawData;
    }
}

void FreeMenuDrawData(HMENU menu) {
    const int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; ++i) {
        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_FTYPE | MIIM_SUBMENU | MIIM_DATA;
        if (!GetMenuItemInfoW(menu, i, TRUE, &info)) continue;
        if (info.hSubMenu) FreeMenuDrawData(info.hSubMenu);
        if ((info.fType & MFT_OWNERDRAW) && info.dwItemData)
            delete reinterpret_cast<MenuDrawData*>(info.dwItemData);
    }
}

void SetMenuBackgroundRecursive(HMENU menu) {
    MENUINFO info{};
    info.cbSize = sizeof(info);
    info.fMask = MIM_BACKGROUND;
    info.hbrBack = g_hMenuBrush;
    SetMenuInfo(menu, &info);
    const int count = GetMenuItemCount(menu);
    for (int i = 0; i < count; ++i) {
        MENUITEMINFOW item{};
        item.cbSize = sizeof(item);
        item.fMask = MIIM_SUBMENU;
        if (GetMenuItemInfoW(menu, i, TRUE, &item) && item.hSubMenu)
            SetMenuBackgroundRecursive(item.hSubMenu);
    }
}

bool MeasureMenuItem(HWND hWnd, MEASUREITEMSTRUCT* measure) {
    if (!measure || measure->CtlType != ODT_MENU || !measure->itemData) return false;
    const auto* data = reinterpret_cast<const MenuDrawData*>(measure->itemData);
    if (data->separator) {
        measure->itemWidth = 1;
        measure->itemHeight = 8;
        return true;
    }
    HDC dc = GetDC(hWnd);
    HGDIOBJ oldFont = g_hUIFont ? SelectObject(dc, g_hUIFont) : nullptr;
    const size_t tab = data->text.find(L'\t');
    const std::wstring label = data->text.substr(0, tab);
    SIZE labelSize{};
    GetTextExtentPoint32W(dc, label.c_str(), static_cast<int>(label.size()), &labelSize);
    SIZE shortcutSize{};
    if (tab != std::wstring::npos) {
        const std::wstring shortcut = data->text.substr(tab + 1);
        GetTextExtentPoint32W(dc, shortcut.c_str(), static_cast<int>(shortcut.size()), &shortcutSize);
    }
    measure->itemHeight = (std::max)(24, GetSystemMetrics(SM_CYMENU));
    measure->itemWidth = static_cast<UINT>(labelSize.cx + shortcutSize.cx +
        (data->topLevel ? 20 : 64));
    if (oldFont) SelectObject(dc, oldFont);
    ReleaseDC(hWnd, dc);
    return true;
}

bool DrawMenuItem(const DRAWITEMSTRUCT* draw) {
    if (!draw || draw->CtlType != ODT_MENU || !draw->itemData) return false;
    const auto* data = reinterpret_cast<const MenuDrawData*>(draw->itemData);
    HDC dc = draw->hDC;
    RECT rc = draw->rcItem;
    if (data->separator) {
        FillRect(dc, &rc, g_hMenuBrush);
        HPEN pen = CreatePen(PS_SOLID, 1, g_darkMode ? RGB(70, 70, 70) : GetSysColor(COLOR_3DSHADOW));
        HGDIOBJ oldPen = SelectObject(dc, pen);
        const int y = (rc.top + rc.bottom) / 2;
        MoveToEx(dc, rc.left + 8, y, nullptr);
        LineTo(dc, rc.right - 8, y);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
        return true;
    }

    const bool selected = (draw->itemState & ODS_SELECTED) != 0;
    const bool disabled = (draw->itemState & (ODS_DISABLED | ODS_GRAYED)) != 0;
    HBRUSH background = selected
        ? CreateSolidBrush(g_darkMode ? RGB(62, 62, 64) : GetSysColor(COLOR_HIGHLIGHT))
        : g_hMenuBrush;
    FillRect(dc, &rc, background);
    if (selected) DeleteObject(background);

    const COLORREF textColor = disabled
        ? (g_darkMode ? RGB(130, 130, 130) : GetSysColor(COLOR_GRAYTEXT))
        : (g_darkMode ? RGB(240, 240, 240) : GetSysColor(COLOR_MENUTEXT));
    SetTextColor(dc, textColor);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ oldFont = g_hUIFont ? SelectObject(dc, g_hUIFont) : nullptr;

    if (!data->topLevel) {
        RECT checkRect{ rc.left + 6, rc.top + 3, rc.left + 26, rc.bottom - 3 };
        if (draw->itemState & ODS_CHECKED) {
            HPEN pen = CreatePen(PS_SOLID, 2, textColor);
            HGDIOBJ oldPen = SelectObject(dc, pen);
            MoveToEx(dc, checkRect.left + 4, (checkRect.top + checkRect.bottom) / 2, nullptr);
            LineTo(dc, checkRect.left + 8, checkRect.bottom - 6);
            LineTo(dc, checkRect.right - 3, checkRect.top + 5);
            SelectObject(dc, oldPen);
            DeleteObject(pen);
        }
    }
    RECT textRect = rc;
    textRect.left += data->topLevel ? 10 : 34;
    textRect.right -= data->hasSubmenu ? 24 : 10;
    const size_t tab = data->text.find(L'\t');
    const std::wstring label = data->text.substr(0, tab);
    RECT labelRect = textRect;
    RECT shortcutRect = textRect;
    std::wstring shortcut;
    if (tab != std::wstring::npos) {
        shortcut = data->text.substr(tab + 1);
        SIZE shortcutSize{};
        GetTextExtentPoint32W(dc, shortcut.c_str(), static_cast<int>(shortcut.size()), &shortcutSize);
        shortcutRect.left = textRect.right - shortcutSize.cx - 4;
        labelRect.right = shortcutRect.left - 8;
    }
    DrawTextW(dc, label.c_str(), static_cast<int>(label.size()), &labelRect,
        DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
    if (tab != std::wstring::npos) {
        DrawTextW(dc, shortcut.c_str(), static_cast<int>(shortcut.size()), &shortcutRect,
            DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
    }
    if (data->hasSubmenu) {
        RECT arrow{ rc.right - 20, rc.top, rc.right - 4, rc.bottom };
        DrawTextW(dc, L">", 1, &arrow, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
    }
    if (oldFont) SelectObject(dc, oldFont);
    return true;
}

HMENU CreateMainMenu() {
    HMENU menu = CreateMenu();
    HMENU fileMenu = CreatePopupMenu();
    HMENU viewMenu = CreatePopupMenu();
    HMENU viewModeMenu = CreatePopupMenu();
    HMENU commandMenu = CreatePopupMenu();
    HMENU toolsMenu = CreatePopupMenu();
    HMENU helpMenu = CreatePopupMenu();

    AppendMenuW(viewModeMenu, MF_STRING | MFT_RADIOCHECK | (g_viewMode == LV_VIEW_DETAILS ? MF_CHECKED : 0),
        ID_VIEW_DETAILS, UiText(L"Chi tiết\tCtrl+D", L"Details\tCtrl+D"));
    AppendMenuW(viewModeMenu, MF_STRING | MFT_RADIOCHECK | (g_viewMode == LV_VIEW_LIST ? MF_CHECKED : 0),
        ID_VIEW_LIST, UiText(L"Danh sách\tCtrl+L", L"List\tCtrl+L"));
    AppendMenuW(viewModeMenu, MF_STRING | MFT_RADIOCHECK | (g_viewMode == LV_VIEW_ICON ? MF_CHECKED : 0),
        ID_VIEW_GRID, UiText(L"Lưới biểu tượng\tCtrl+G", L"Icon grid\tCtrl+G"));
    AppendMenuW(viewMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(viewModeMenu),
        UiText(L"Kiểu hiển thị", L"View mode"));
    AppendMenuW(viewMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(fileMenu, MF_STRING, ID_CTX_OPEN,
        UiText(L"Mở mục đang chọn\tCtrl+O", L"Open selected item\tCtrl+O"));
    AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(fileMenu, MF_STRING, ID_MENU_EXIT, UiText(L"Thoát\tAlt+X", L"Exit\tAlt+X"));
    AppendMenuW(viewMenu, MF_STRING | (g_showPreview ? MF_CHECKED : 0), ID_VIEW_PREVIEW,
        UiText(L"Preview file", L"File preview"));
    AppendMenuW(viewMenu, MF_STRING | (g_showTree ? MF_CHECKED : 0), ID_BTN_TREE,
        UiText(L"Cây thư mục\tAlt+T", L"Folder tree\tAlt+T"));
    AppendMenuW(viewMenu, MF_STRING | (g_showHistory ? MF_CHECKED : 0), ID_VIEW_HISTORY,
        UiText(L"Lịch sử thư mục\tF10", L"Folder history\tF10"));
    AppendMenuW(viewMenu, MF_STRING | (g_darkMode ? MF_CHECKED : 0), ID_VIEW_DARK,
        UiText(L"Giao diện tối", L"Dark theme"));
    HMENU languageMenu = CreatePopupMenu();
    AppendMenuW(languageMenu, MF_STRING | (!g_english ? MF_CHECKED : 0), ID_LANGUAGE_VIETNAMESE, L"Tiếng Việt");
    AppendMenuW(languageMenu, MF_STRING | (g_english ? MF_CHECKED : 0), ID_LANGUAGE_ENGLISH, L"English");
    AppendMenuW(viewMenu, MF_POPUP, reinterpret_cast<UINT_PTR>(languageMenu),
        UiText(L"Ngôn ngữ", L"Language"));
    // Menu Lệnh hợp nhất: nhóm phím chức năng F2..F10, sau đó nhóm thao tác Clipboard
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F2, UiText(L"Đổi tên\tF2", L"Rename\tF2"));
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F3, UiText(L"Tìm kiếm\tF3", L"Search\tF3"));
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F4, UiText(L"Mở / Sửa\tF4", L"Open / Edit\tF4"));
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F6, UiText(L"Di chuyển\tF6", L"Move\tF6"));
    AppendMenuW(commandMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F7, UiText(L"Tạo thư mục\tF7", L"New folder\tF7"));
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F8, UiText(L"Xóa\tF8", L"Delete\tF8"));
    AppendMenuW(commandMenu, MF_STRING | (g_showHistory ? MF_CHECKED : 0), ID_VIEW_HISTORY,
        UiText(L"Lịch sử thư mục\tF10", L"Folder history\tF10"));
    AppendMenuW(commandMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F5, UiText(L"Sao chép\tF5 / Ctrl+C", L"Copy\tF5 / Ctrl+C"));
    AppendMenuW(commandMenu, MF_STRING, ID_CTX_CUT, UiText(L"Cắt\tCtrl+X", L"Cut\tCtrl+X"));
    AppendMenuW(commandMenu, MF_STRING, ID_BTN_F9, UiText(L"Dán\tF9 / Ctrl+V", L"Paste\tF9 / Ctrl+V"));
    AppendMenuW(toolsMenu, MF_STRING, ID_TOOL_SEARCH, UiText(L"Tìm kiếm...", L"Search..."));
    AppendMenuW(toolsMenu, MF_STRING, ID_TOOL_RENAME, UiText(L"Đổi tên hàng loạt...", L"Batch rename..."));
    AppendMenuW(toolsMenu, MF_STRING, ID_TOOL_TERMINAL, UiText(L"Mở Terminal", L"Open Terminal"));
    AppendMenuW(helpMenu, MF_STRING, ID_MENU_ABOUT, UiText(L"Giới thiệu xFile\tF1", L"About xFile\tF1"));

    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), UiText(L"Tệp", L"File"));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(viewMenu), UiText(L"Xem", L"View"));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(commandMenu), UiText(L"Lệnh", L"Commands"));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(toolsMenu), UiText(L"Công cụ", L"Tools"));
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), UiText(L"Trợ giúp", L"Help"));
    if (g_darkMode) MakeMenuDark(menu, true);
    return menu;
}

// ============================================================================
// Menu ngữ cảnh gốc của Windows (IContextMenu) - giống Explorer
// Mục "Open with", "Send to", "Properties", mục của phần mềm đã cài (7-Zip...) do
// shell cung cấp. xFile chèn thêm vài mục riêng ở trên cùng.
// ============================================================================
constexpr UINT kShellCmdFirst = 40000;
constexpr UINT kShellCmdLast = 49000;
constexpr UINT kCtxOpenHere = 50001;
constexpr UINT kCtxCopyToPane = 50002;
constexpr UINT kCtxMoveToPane = 50003;

// Trả về true nếu đã hiện menu gốc của Windows (không cần menu dự phòng).
bool ShowShellItemContextMenu(int paneIdx, int itemIdx, POINT screenPoint) {
    PaneState& pane = g_panes[paneIdx];
    if (itemIdx < 0 || itemIdx >= static_cast<int>(pane.entries.size())) return false;

    g_activePane = paneIdx;
    SetFocus(pane.hListView);
    if (!(ListView_GetItemState(pane.hListView, itemIdx, LVIS_SELECTED) & LVIS_SELECTED)) {
        ListView_SetItemState(pane.hListView, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(pane.hListView, itemIdx, LVIS_SELECTED | LVIS_FOCUSED,
            LVIS_SELECTED | LVIS_FOCUSED);
    }
    UpdateStatusBar();
    UpdatePreview(paneIdx);

    const std::vector<std::wstring> paths = GetSelectedPaths(paneIdx);
    if (paths.empty()) return false;

    PIDLIST_ABSOLUTE folderPidl = nullptr;
    if (FAILED(SHParseDisplayName(pane.currentDir.c_str(), nullptr, &folderPidl, 0, nullptr)))
        return false;
    IShellFolder* folder = nullptr;
    const HRESULT bindResult = SHBindToObject(nullptr, folderPidl, nullptr, IID_IShellFolder,
        reinterpret_cast<void**>(&folder));
    CoTaskMemFree(folderPidl);
    if (FAILED(bindResult) || !folder) return false;

    std::vector<PIDLIST_RELATIVE> pidls;
    std::vector<PCUITEMID_CHILD> children;
    for (const auto& path : paths) {
        const size_t slash = path.find_last_of(L'\\');
        std::wstring name = (slash == std::wstring::npos) ? path : path.substr(slash + 1);
        PIDLIST_RELATIVE pidl = nullptr;
        if (SUCCEEDED(folder->ParseDisplayName(g_hMainWnd, nullptr, name.data(), nullptr,
                &pidl, nullptr))) {
            pidls.push_back(pidl);
            children.push_back(pidl);
        }
    }

    IContextMenu* shellMenu = nullptr;
    if (!pidls.empty()) {
        folder->GetUIObjectOf(g_hMainWnd, static_cast<UINT>(pidls.size()),
            children.data(), IID_IContextMenu, nullptr,
            reinterpret_cast<void**>(&shellMenu));
    }

    bool shown = false;
    HMENU menu = shellMenu ? CreatePopupMenu() : nullptr;
    if (menu && SUCCEEDED(shellMenu->QueryContextMenu(menu, 0, kShellCmdFirst, kShellCmdLast,
            CMF_NORMAL | CMF_EXPLORE))) {
        // Chèn mục riêng của xFile lên đầu (chèn ngược để giữ đúng thứ tự)
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, kCtxMoveToPane,
            UiText(L"Di chuyển sang khung bên kia", L"Move to other pane"));
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, kCtxCopyToPane,
            UiText(L"Sao chép sang khung bên kia", L"Copy to other pane"));
        if (pane.entries[itemIdx].isDirectory) {
            InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, kCtxOpenHere,
                UiText(L"Mở trong khung hiện tại", L"Open in this pane"));
        }

        const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
            screenPoint.x, screenPoint.y, 0, g_hMainWnd, nullptr);
        if (command == kCtxOpenHere) {
            ActivateItem(paneIdx, itemIdx);
        } else if (command == kCtxCopyToPane || command == kCtxMoveToPane) {
            SendMessageW(g_hMainWnd, WM_COMMAND,
                command == kCtxCopyToPane ? ID_CTX_COPY : ID_CTX_MOVE, 0);
        } else if (command >= kShellCmdFirst && command <= kShellCmdLast) {
            CMINVOKECOMMANDINFOEX info{};
            info.cbSize = sizeof(info);
            info.fMask = CMIC_MASK_ASYNCOK;
            info.hwnd = g_hMainWnd;
            info.lpVerb = MAKEINTRESOURCEA(command - kShellCmdFirst);
            info.nShow = SW_SHOWNORMAL;
            shellMenu->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info));
            // Verb của shell có thể đã đổi tên/xóa/mở tệp: nạp lại cả hai khung
            LoadDirectory(0, g_panes[0].currentDir, false, false);
            LoadDirectory(1, g_panes[1].currentDir, false, false);
        }
        shown = true;
    }

    if (menu) DestroyMenu(menu);
    if (shellMenu) shellMenu->Release();
    folder->Release();
    for (auto* pidl : pidls) CoTaskMemFree(pidl);
    return shown;
}

void ShowListContextMenu(int paneIdx, int itemIdx, POINT screenPoint) {
    if (ShowShellItemContextMenu(paneIdx, itemIdx, screenPoint)) return;
    PaneState& pane = g_panes[paneIdx];
    if (itemIdx < 0 || itemIdx >= static_cast<int>(pane.entries.size())) return;
    g_activePane = paneIdx;
    SetFocus(pane.hListView);
    if (!(ListView_GetItemState(pane.hListView, itemIdx, LVIS_SELECTED) & LVIS_SELECTED)) {
        ListView_SetItemState(pane.hListView, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_SetItemState(pane.hListView, itemIdx, LVIS_SELECTED | LVIS_FOCUSED,
            LVIS_SELECTED | LVIS_FOCUSED);
    }
    UpdateStatusBar();
    UpdatePreview(paneIdx);

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_CTX_OPEN, UiText(L"Mở", L"Open"));
    if (!pane.entries[itemIdx].isDirectory) {
        AppendMenuW(menu, MF_STRING, ID_CTX_EDIT, UiText(L"Mở bằng ứng dụng mặc định", L"Open with default app"));
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_CTX_COPY, UiText(L"Sao chép sang khung bên kia", L"Copy to other pane"));
    AppendMenuW(menu, MF_STRING, ID_CTX_MOVE, UiText(L"Di chuyển sang khung bên kia", L"Move to other pane"));
    AppendMenuW(menu, MF_STRING, ID_CTX_RENAME, UiText(L"Đổi tên", L"Rename"));
    AppendMenuW(menu, MF_STRING, ID_CTX_NEW_FOLDER, UiText(L"Tạo thư mục mới", L"New folder"));
    AppendMenuW(menu, MF_STRING, ID_CTX_DELETE, UiText(L"Xóa", L"Delete"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_CTX_PROPERTIES, UiText(L"Thuộc tính", L"Properties"));
    if (g_darkMode) {
        MakeMenuDark(menu, false);
        SetMenuBackgroundRecursive(menu);
    }
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
        screenPoint.x, screenPoint.y, 0, g_hMainWnd, nullptr);
    FreeMenuDrawData(menu);
    DestroyMenu(menu);
    if (command) SendMessageW(g_hMainWnd, WM_COMMAND, command, 0);
}

std::wstring NormalizeMenuLabel(std::wstring text) {
    text.erase(std::remove(text.begin(), text.end(), L'&'), text.end());
    while (!text.empty() && (text.back() == L' ' || text.back() == L'.' || text.back() == L'\u2026'))
        text.pop_back();
    size_t start = 0;
    while (start < text.size() && text[start] == L' ') ++start;
    text.erase(0, start);
    for (auto& ch : text) ch = static_cast<wchar_t>(towlower(ch));
    return text;
}

void CollapseMenuSeparators(HMENU menu) {
    bool previousSeparator = true;
    for (int i = 0; i < GetMenuItemCount(menu);) {
        const UINT state = GetMenuState(menu, i, MF_BYPOSITION);
        if (state & MF_SEPARATOR) {
            if (previousSeparator) {
                RemoveMenu(menu, i, MF_BYPOSITION);
                continue;
            }
            previousSeparator = true;
        } else {
            previousSeparator = false;
        }
        ++i;
    }
    const int count = GetMenuItemCount(menu);
    if (count > 0 && (GetMenuState(menu, count - 1, MF_BYPOSITION) & MF_SEPARATOR))
        RemoveMenu(menu, count - 1, MF_BYPOSITION);
}

// Bỏ mục menu (kể cả menu con) có nhãn trùng với một trong các nhãn đã chuẩn hóa.
void RemoveMenuItemByLabels(HMENU menu, std::initializer_list<const wchar_t*> labels) {
    bool removed = false;
    for (int i = GetMenuItemCount(menu) - 1; i >= 0; --i) {
        wchar_t buffer[128]{};
        GetMenuStringW(menu, i, buffer, 128, MF_BYPOSITION);
        const std::wstring label = NormalizeMenuLabel(buffer);
        for (const wchar_t* target : labels) {
            if (label == target) {
                RemoveMenu(menu, i, MF_BYPOSITION);
                removed = true;
                break;
            }
        }
    }
    if (removed) CollapseMenuSeparators(menu);
}

bool IsMenuEmpty(HMENU menu) {
    for (int i = 0; i < GetMenuItemCount(menu); ++i) {
        const UINT state = GetMenuState(menu, i, MF_BYPOSITION);
        if (state & MF_SEPARATOR) continue;
        wchar_t buffer[128]{};
        GetMenuStringW(menu, i, buffer, 128, MF_BYPOSITION);
        if (!NormalizeMenuLabel(buffer).empty()) return false;
    }
    return true;
}

// Bỏ các menu con rỗng (ví dụ "Give access to" khi shell không cung cấp mục nào).
void RemoveEmptySubmenus(HMENU menu) {
    bool removed = false;
    for (int i = GetMenuItemCount(menu) - 1; i >= 0; --i) {
        HMENU submenu = GetSubMenu(menu, i);
        if (submenu && IsMenuEmpty(submenu)) {
            RemoveMenu(menu, i, MF_BYPOSITION);
            removed = true;
        }
    }
    if (removed) CollapseMenuSeparators(menu);
}

// Menu nền gốc của Windows (Xem, Sắp xếp, Làm mới, Thuộc tính...).
// Trả về true nếu đã hiện menu gốc (không cần menu dự phòng).
bool ShowShellBackgroundContextMenu(int paneIdx, POINT screenPoint) {
    PaneState& pane = g_panes[paneIdx];
    PIDLIST_ABSOLUTE folderPidl = nullptr;
    if (FAILED(SHParseDisplayName(pane.currentDir.c_str(), nullptr, &folderPidl, 0, nullptr)))
        return false;
    IShellFolder* folder = nullptr;
    const HRESULT bindResult = SHBindToObject(nullptr, folderPidl, nullptr, IID_IShellFolder,
        reinterpret_cast<void**>(&folder));
    CoTaskMemFree(folderPidl);
    if (FAILED(bindResult) || !folder) return false;

    IContextMenu* shellMenu = nullptr;
    const HRESULT viewResult = folder->CreateViewObject(g_hMainWnd, IID_IContextMenu,
        reinterpret_cast<void**>(&shellMenu));
    folder->Release();
    if (FAILED(viewResult) || !shellMenu) return false;

    HMENU menu = CreatePopupMenu();
    if (!menu) {
        shellMenu->Release();
        return false;
    }

    bool shown = false;
    if (SUCCEEDED(shellMenu->QueryContextMenu(menu, 0, kShellCmdFirst, kShellCmdLast,
            CMF_NORMAL | CMF_EXPLORE))) {
        // Bỏ mục "Dán" và "Tạo mới" của shell để tránh trùng lặp và menu "New" rỗng.
        RemoveMenuItemByLabels(menu, { L"paste", L"dán", L"new", L"mới", L"tạo mới", L"tạo mục mới" });
        // Bỏ các menu con rỗng của shell (như "Give access to").
        RemoveEmptySubmenus(menu);

        // Dùng mục Dán / Tạo mới của xFile ở đầu menu.
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, ID_CTX_NEW_FOLDER,
            UiText(L"Tạo thư mục mới\tF7", L"New folder\tF7"));
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING, ID_CTX_NEW_FILE,
            UiText(L"Tạo tệp mới", L"New file"));
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_SEPARATOR, 0, nullptr);
        InsertMenuW(menu, 0, MF_BYPOSITION | MF_STRING |
            (HasPasteableClipboard() ? MF_ENABLED : MF_GRAYED), ID_CTX_PASTE,
            UiText(L"Dán\tCtrl+V", L"Paste\tCtrl+V"));

        const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
            screenPoint.x, screenPoint.y, 0, g_hMainWnd, nullptr);
        if (command == ID_CTX_NEW_FILE || command == ID_CTX_NEW_FOLDER || command == ID_CTX_PASTE) {
            SendMessageW(g_hMainWnd, WM_COMMAND, command, 0);
        } else if (command >= kShellCmdFirst && command <= kShellCmdLast) {
            CMINVOKECOMMANDINFOEX info{};
            info.cbSize = sizeof(info);
            info.fMask = CMIC_MASK_ASYNCOK;
            info.hwnd = g_hMainWnd;
            info.lpVerb = MAKEINTRESOURCEA(command - kShellCmdFirst);
            info.nShow = SW_SHOWNORMAL;
            shellMenu->InvokeCommand(reinterpret_cast<LPCMINVOKECOMMANDINFO>(&info));
            // Verb của shell (Dán, Tạo mới, Làm mới...) có thể đổi nội dung thư mục
            LoadDirectory(0, g_panes[0].currentDir, false, false);
            LoadDirectory(1, g_panes[1].currentDir, false, false);
        }
        shown = true;
    }

    DestroyMenu(menu);
    shellMenu->Release();
    return shown;
}

// Menu chuột phải tại vùng trống của danh sách (không có mục nào dưới con trỏ)
void ShowEmptyListContextMenu(int paneIdx, POINT screenPoint) {
    g_activePane = paneIdx;
    SetFocus(g_panes[paneIdx].hListView);
    UpdateStatusBar();
    if (ShowShellBackgroundContextMenu(paneIdx, screenPoint)) return;

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | (HasPasteableClipboard() ? MF_ENABLED : MF_GRAYED),
        ID_CTX_PASTE, UiText(L"Dán\tCtrl+V", L"Paste\tCtrl+V"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_CTX_NEW_FILE, UiText(L"Tạo tệp mới", L"New file"));
    AppendMenuW(menu, MF_STRING, ID_CTX_NEW_FOLDER, UiText(L"Tạo thư mục mới\tF7", L"New folder\tF7"));
    if (g_darkMode) {
        MakeMenuDark(menu, false);
        SetMenuBackgroundRecursive(menu);
    }
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
        screenPoint.x, screenPoint.y, 0, g_hMainWnd, nullptr);
    FreeMenuDrawData(menu);
    DestroyMenu(menu);
    if (command) SendMessageW(g_hMainWnd, WM_COMMAND, command, 0);
}

void ShowTreeContextMenu(HTREEITEM item, POINT screenPoint) {
    if (!item) return;
    TreeView_SelectItem(g_hTreeView, item);
    TVITEMW tvi{};
    tvi.mask = TVIF_PARAM;
    tvi.hItem = item;
    if (!TreeView_GetItem(g_hTreeView, &tvi) || !tvi.lParam) return;
    const std::wstring path = reinterpret_cast<TreeNodeData*>(tvi.lParam)->fullPath;

    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_TREE_OPEN_ACTIVE, UiText(L"Mở trong khung đang dùng", L"Open in active pane"));
    AppendMenuW(menu, MF_STRING, ID_TREE_OPEN_LEFT, UiText(L"Mở trong khung trái", L"Open in left pane"));
    AppendMenuW(menu, MF_STRING, ID_TREE_OPEN_RIGHT, UiText(L"Mở trong khung phải", L"Open in right pane"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_TREE_COPY, UiText(L"Sao chép\tCtrl+C", L"Copy\tCtrl+C"));
    AppendMenuW(menu, MF_STRING, ID_TREE_CUT, UiText(L"Cắt\tCtrl+X", L"Cut\tCtrl+X"));
    AppendMenuW(menu, MF_STRING, ID_TREE_PASTE, UiText(L"Dán\tCtrl+V", L"Paste\tCtrl+V"));
    if (g_darkMode) {
        MakeMenuDark(menu, false);
        SetMenuBackgroundRecursive(menu);
    }
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON,
        screenPoint.x, screenPoint.y, 0, g_hMainWnd, nullptr);
    FreeMenuDrawData(menu);
    DestroyMenu(menu);
    if (command == ID_TREE_OPEN_ACTIVE) LoadDirectory(g_activePane, path);
    else if (command == ID_TREE_OPEN_LEFT) LoadDirectory(0, path);
    else if (command == ID_TREE_OPEN_RIGHT) LoadDirectory(1, path);
    else if (command == ID_TREE_COPY) CopyPathToCopyBuffer(path, false);
    else if (command == ID_TREE_CUT) CopyPathToCopyBuffer(path, true);
    else if (command == ID_TREE_PASTE) PasteIntoDirectory(path);
}

void ApplyTheme() {
    if (g_hWindowBrush) DeleteObject(g_hWindowBrush);
    if (g_hControlBrush) DeleteObject(g_hControlBrush);
    if (g_hMenuBrush) DeleteObject(g_hMenuBrush);
    if (g_hButtonBrush) DeleteObject(g_hButtonBrush);
    if (g_hButtonBorderBrush) DeleteObject(g_hButtonBorderBrush);
    const COLORREF background = g_darkMode ? RGB(30, 30, 30) : GetSysColor(COLOR_BTNFACE);
    const COLORREF control = g_darkMode ? RGB(37, 37, 38) : GetSysColor(COLOR_WINDOW);
    g_hWindowBrush = CreateSolidBrush(background);
    g_hControlBrush = CreateSolidBrush(control);
    g_hMenuBrush = CreateSolidBrush(g_darkMode ? RGB(37, 37, 38) : GetSysColor(COLOR_MENU));
    g_hButtonBrush = CreateSolidBrush(g_darkMode ? RGB(48, 48, 50) : GetSysColor(COLOR_BTNFACE));
    g_hButtonBorderBrush = CreateSolidBrush(g_darkMode ? RGB(85, 85, 88) : GetSysColor(COLOR_BTNSHADOW));
    if (g_hTreeView) {
        TreeView_SetBkColor(g_hTreeView, control);
        TreeView_SetTextColor(g_hTreeView, g_darkMode ? RGB(230, 230, 230) : GetSysColor(COLOR_WINDOWTEXT));
    }
    for (auto& pane : g_panes) {
        if (pane.hListView) {
            ListView_SetBkColor(pane.hListView, control);
            ListView_SetTextBkColor(pane.hListView, control);
            ListView_SetTextColor(pane.hListView, g_darkMode ? RGB(230, 230, 230) : GetSysColor(COLOR_WINDOWTEXT));
        }
    }
    HMENU menu = GetMenu(g_hMainWnd);
    if (menu) SetMenuBackgroundRecursive(menu);
    auto applyButtonStyle = [](HWND button) {
        if (!button) return;
        const LONG_PTR style = GetWindowLongPtrW(button, GWL_STYLE);
        SetWindowLongPtrW(button, GWL_STYLE, (style & ~BS_TYPEMASK) | BS_OWNERDRAW);
        SetWindowPos(button, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
        RedrawWindow(button, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_FRAME);
    };
    for (HWND button : g_hToolbarBtns) applyButtonStyle(button);
    for (HWND button : g_hFuncBtns) applyButtonStyle(button);
    for (HWND button : g_hDriveBtns) applyButtonStyle(button);
    InvalidateRect(g_hMainWnd, nullptr, TRUE);
    for (auto& pane : g_panes) {
        InvalidateRect(pane.hPathEdit, nullptr, TRUE);
        InvalidateRect(pane.hListView, nullptr, TRUE);
    }
    InvalidateRect(g_hTreeView, nullptr, TRUE);
    InvalidateRect(g_hHistoryList, nullptr, TRUE);
    for (HWND preview : g_hPreviewText)
        if (preview) InvalidateRect(preview, nullptr, TRUE);
    InvalidateRect(g_hStatusBar, nullptr, TRUE);
    for (HWND button : g_hToolbarBtns) InvalidateRect(button, nullptr, TRUE);
    for (HWND button : g_hFuncBtns) if (button) InvalidateRect(button, nullptr, TRUE);
    for (HWND button : g_hDriveBtns) InvalidateRect(button, nullptr, TRUE);
}

// ============================================================================
// Bố cục 3 cột linh hoạt (1/3 Folder Tree + 2/3 Dual-Pane)
// ============================================================================
void LayoutControls(int width, int height) {
    if (width <= 0 || height <= 0) return;

    const int statusHeight = 24;
    const int funcBarHeight = 30;
    const int pathHeight = 26;
    const int toolbarHeight = 34;
    const int previewLabelHeight = 22;
    const int splitterWidth = 5;
    const int previewSplitterHeight = 5;

    int contentHeight = height - statusHeight - funcBarHeight;
    if (contentHeight < 60) contentHeight = 60;

    const int driveCount = static_cast<int>(g_hDriveBtns.size());
    const int driveButtonWidth = driveCount == 0 ? 0 :
        (std::min)(46, (std::max)(30, (width * 32 / 100) / driveCount));
    for (int i = 0; i < driveCount; ++i) {
        MoveWindow(g_hDriveBtns[i], i * driveButtonWidth, 2, driveButtonWidth - 2, toolbarHeight - 4, TRUE);
    }
    const int toolStartX = driveCount * driveButtonWidth + (driveCount ? 4 : 0);
    const int toolSpace = (std::max)(0, width - toolStartX);
    const int toolButtonWidth = g_hToolbarBtns.empty() ? toolSpace :
        toolSpace / static_cast<int>(g_hToolbarBtns.size());
    for (size_t i = 0; i < g_hToolbarBtns.size(); ++i) {
        const int x = toolStartX + static_cast<int>(i) * toolButtonWidth;
        const int buttonWidth = (i + 1 == g_hToolbarBtns.size()) ? width - x : toolButtonWidth;
        MoveWindow(g_hToolbarBtns[i], x, 2, buttonWidth - 2, toolbarHeight - 4, TRUE);
    }

    int treeWidth = g_showTree ? static_cast<int>(width * g_treeRatio) : 0;
    if (g_showTree) {
        treeWidth = (std::clamp)(treeWidth, 140, width / 2);
        const int treeAreaHeight = (std::max)(0, contentHeight - toolbarHeight);
        const int historyLabelHeight = g_showHistory ? previewLabelHeight : 0;
        const int historyHeight = g_showHistory
            ? (std::min)((std::max)(0, treeAreaHeight - historyLabelHeight),
                (std::max)(64, treeAreaHeight / 4))
            : 0;
        const int treeHeight = (std::max)(0, treeAreaHeight - historyHeight - historyLabelHeight);
        MoveWindow(g_hTreeView, 0, toolbarHeight, treeWidth, treeHeight, TRUE);
        MoveWindow(g_hHistoryLabel, 0, toolbarHeight + treeHeight, treeWidth, historyLabelHeight, TRUE);
        MoveWindow(g_hHistoryList, 0, toolbarHeight + treeHeight + historyLabelHeight,
            treeWidth, historyHeight, TRUE);
        ShowWindow(g_hHistoryLabel, g_showHistory ? SW_SHOW : SW_HIDE);
        ShowWindow(g_hHistoryList, g_showHistory ? SW_SHOW : SW_HIDE);
    } else {
        ShowWindow(g_hHistoryLabel, SW_HIDE);
        ShowWindow(g_hHistoryList, SW_HIDE);
    }

    int panesStartX = g_showTree ? (treeWidth + splitterWidth) : 0;
    int panesTotalWidth = width - panesStartX;
    int leftWidth = static_cast<int>((panesTotalWidth - splitterWidth) * g_paneSplitRatio);
    leftWidth = (std::clamp)(leftWidth, 120, panesTotalWidth - 120);
    int rightStartX = panesStartX + leftWidth + splitterWidth;
    int rightWidth = width - rightStartX;

    int paneAreaHeight = (std::max)(0, contentHeight - toolbarHeight - pathHeight);
    int previewHeight = 0;
    if (g_showPreview) {
        const int previewAvailable = (std::max)(0, paneAreaHeight - previewLabelHeight - previewSplitterHeight);
        previewHeight = static_cast<int>(previewAvailable * g_previewRatio);
        if (previewAvailable >= 130)
            previewHeight = (std::clamp)(previewHeight, 60, previewAvailable - 70);
        else
            previewHeight = previewAvailable / 2;
    }
    int listHeight = paneAreaHeight - previewHeight -
        (g_showPreview ? previewLabelHeight + previewSplitterHeight : 0);
    listHeight = (std::max)(0, listHeight);

    // Khung Trái
    MoveWindow(g_panes[0].hPathEdit, panesStartX, toolbarHeight, leftWidth, pathHeight, TRUE);
    MoveWindow(g_panes[0].hListView, panesStartX, toolbarHeight + pathHeight, leftWidth, listHeight, TRUE);

    // Khung Phải
    MoveWindow(g_panes[1].hPathEdit, rightStartX, toolbarHeight, rightWidth, pathHeight, TRUE);
    MoveWindow(g_panes[1].hListView, rightStartX, toolbarHeight + pathHeight, rightWidth, listHeight, TRUE);

    const int previewY = toolbarHeight + pathHeight + listHeight + previewSplitterHeight;
    for (int i = 0; i < 2; ++i) {
        ShowWindow(g_hPreviewLabel[i], g_showPreview ? SW_SHOW : SW_HIDE);
        ShowWindow(g_hPreviewText[i], g_showPreview ? SW_SHOW : SW_HIDE);
        if (g_showPreview) {
            const int paneX = i == 0 ? panesStartX : rightStartX;
            const int paneWidth = i == 0 ? leftWidth : rightWidth;
            MoveWindow(g_hPreviewLabel[i], paneX, previewY, paneWidth, previewLabelHeight, TRUE);
            MoveWindow(g_hPreviewText[i], paneX, previewY + previewLabelHeight, paneWidth,
                previewHeight, TRUE);
        }
    }

    // Thanh trạng thái
    MoveWindow(g_hStatusBar, 0, contentHeight, width, statusHeight, TRUE);

    // Thanh phím chức năng F2..F10, Alt+T
    constexpr int functionButtonCount = static_cast<int>(_countof(g_hFuncBtns));
    int btnWidth = width / functionButtonCount;
    for (int i = 0; i < functionButtonCount; ++i) {
        int bx = i * btnWidth;
        int bw = (i == functionButtonCount - 1) ? (width - bx) : btnWidth;
        MoveWindow(g_hFuncBtns[i], bx, contentHeight + statusHeight, bw, funcBarHeight, TRUE);
    }
}

// ============================================================================
// Subclass Path Edit để gõ đường dẫn trực tiếp + nhấn Enter
// ============================================================================
LRESULT CALLBACK PathEditProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR) {
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        wchar_t buf[MAX_PATH] = {};
        GetWindowTextW(hWnd, buf, MAX_PATH);
        int paneIdx = (uIdSubclass == ID_LEFT_PATH) ? 0 : 1;
        g_activePane = paneIdx;
        LoadDirectory(paneIdx, buf, true);
        SetFocus(g_panes[paneIdx].hListView);
        return 0;
    }
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

bool DrawButtonItem(const DRAWITEMSTRUCT* draw) {
    if (!draw || draw->CtlType != ODT_BUTTON) return false;
    HDC dc = draw->hDC;
    RECT rc = draw->rcItem;
    FillRect(dc, &rc, g_hButtonBrush);
    if (draw->itemState & ODS_SELECTED) {
        RECT inner = rc;
        InflateRect(&inner, -1, -1);
        HBRUSH pressed = CreateSolidBrush(g_darkMode ? RGB(62, 62, 65) : GetSysColor(COLOR_3DLIGHT));
        FillRect(dc, &inner, pressed);
        DeleteObject(pressed);
    }
    FrameRect(dc, &rc, g_hButtonBorderBrush);

    wchar_t text[256]{};
    GetWindowTextW(draw->hwndItem, text, static_cast<int>(_countof(text)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, (draw->itemState & ODS_DISABLED)
        ? (g_darkMode ? RGB(130, 130, 130) : GetSysColor(COLOR_GRAYTEXT))
        : (g_darkMode ? RGB(240, 240, 240) : GetSysColor(COLOR_BTNTEXT)));
    HGDIOBJ oldFont = g_hUIFont ? SelectObject(dc, g_hUIFont) : nullptr;
    RECT textRect = rc;
    InflateRect(&textRect, -4, -2);
    DrawTextW(dc, text, -1, &textRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (oldFont) SelectObject(dc, oldFont);
    if (draw->itemState & ODS_FOCUS) {
        InflateRect(&rc, -4, -4);
        DrawFocusRect(dc, &rc);
    }
    return true;
}

LRESULT CALLBACK PromptDialogProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam,
    UINT_PTR subclassId, DWORD_PTR) {
    if (msg == WM_DRAWITEM && DrawButtonItem(reinterpret_cast<const DRAWITEMSTRUCT*>(lParam)))
        return TRUE;
    if (msg == WM_ERASEBKGND) {
        RECT rc{};
        GetClientRect(hWnd, &rc);
        FillRect(reinterpret_cast<HDC>(wParam), &rc, g_hWindowBrush);
        return 1;
    }
    if (msg == WM_CTLCOLORSTATIC || msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORBTN) {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, g_darkMode ? RGB(235, 235, 235) : GetSysColor(COLOR_WINDOWTEXT));
        SetBkMode(dc, OPAQUE);
        if (msg == WM_CTLCOLOREDIT)
            SetBkColor(dc, g_darkMode ? RGB(37, 37, 38) : GetSysColor(COLOR_WINDOW));
        else
            SetBkColor(dc, g_darkMode ? RGB(30, 30, 30) : GetSysColor(COLOR_BTNFACE));
        return reinterpret_cast<LRESULT>(
            msg == WM_CTLCOLOREDIT ? g_hControlBrush : g_hWindowBrush);
    }
    if (msg == WM_NCDESTROY) RemoveWindowSubclass(hWnd, PromptDialogProc, subclassId);
    return DefSubclassProc(hWnd, msg, wParam, lParam);
}

// ============================================================================
// Window Procedure chính
// ============================================================================
LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g_hMainWnd = hWnd;
        LoadAppSettings();
        SetMenu(hWnd, CreateMainMenu());
        g_hUIFont = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
        g_hMonoFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

        // Lấy System Image List
        SHFILEINFOW sfi{};
        g_hSysImageListSmall = reinterpret_cast<HIMAGELIST>(
            SHGetFileInfoW(L"C:\\", 0, &sfi, sizeof(sfi), SHGFI_SYSICONINDEX | SHGFI_SMALLICON));
        SHFILEINFOW largeIconInfo{};
        g_hSysImageListLarge = reinterpret_cast<HIMAGELIST>(
            SHGetFileInfoW(L"C:\\", 0, &largeIconInfo, sizeof(largeIconInfo),
                SHGFI_SYSICONINDEX | SHGFI_LARGEICON));

        const DWORD driveMask = GetLogicalDrives();
        for (int i = 0; i < 26; ++i) {
            if (!(driveMask & (1u << i))) continue;
            wchar_t label[] = { static_cast<wchar_t>(L'A' + i), L':', L'\0' };
            HWND button = CreateWindowW(L"BUTTON", label, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                0, 0, 44, 30, hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ID_DRIVE_BASE + i)),
                g_hInst, nullptr);
            SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
            g_hDriveBtns.push_back(button);
        }

        const wchar_t* toolbarLabels[] = {
            L"Cây", L"Quay lại", L"Lên", L"Làm mới", L"Tìm kiếm", L"Đổi tên nhiều", L"Terminal"
        };
        const int toolbarIds[] = {
            ID_BTN_TREE, ID_TOOL_BACK, ID_TOOL_UP, ID_TOOL_REFRESH,
            ID_TOOL_SEARCH, ID_TOOL_RENAME, ID_TOOL_TERMINAL
        };
        for (int i = 0; i < 7; ++i) {
            HWND button = CreateWindowW(L"BUTTON", toolbarLabels[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                0, 0, 90, 30, hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(toolbarIds[i])),
                g_hInst, nullptr);
            SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
            g_hToolbarBtns.push_back(button);
        }

        // 1. Cây thư mục bên trái (1/3)
        g_hTreeView = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
            WS_CHILD | WS_VISIBLE | TVS_HASLINES | TVS_LINESATROOT | TVS_HASBUTTONS | TVS_SHOWSELALWAYS,
            0, 0, 100, 100, hWnd, reinterpret_cast<HMENU>(ID_TREE_VIEW), g_hInst, nullptr);
        TreeView_SetImageList(g_hTreeView, g_hSysImageListSmall, TVSIL_NORMAL);
        SendMessageW(g_hTreeView, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
        g_hHistoryLabel = CreateWindowW(L"STATIC", L"Lịch sử thư mục",
            WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 0, 0, 100, 22, hWnd, nullptr, g_hInst, nullptr);
        SendMessageW(g_hHistoryLabel, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
        g_hHistoryList = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
            WS_CHILD | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
            0, 0, 100, 100, hWnd, reinterpret_cast<HMENU>(ID_HISTORY_LIST), g_hInst, nullptr);
        SendMessageW(g_hHistoryList, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);

        // 2. Tạo 2 khung duyệt file (Path Edit + Virtual ListView)
        const wchar_t* colNames[] = { L"Tên tệp", L"Loại", L"Kích thước", L"Ngày sửa đổi" };
        const int colWidths[] = { 230, 65, 95, 130 };
        const int colFmts[] = { LVCFMT_LEFT, LVCFMT_LEFT, LVCFMT_RIGHT, LVCFMT_LEFT };

        for (int i = 0; i < 2; ++i) {
            UINT pathId = (i == 0) ? ID_LEFT_PATH : ID_RIGHT_PATH;
            UINT listId = (i == 0) ? ID_LEFT_LIST : ID_RIGHT_LIST;

            g_panes[i].hPathEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"C:\\",
                WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0, 100, 26,
                hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(pathId)), g_hInst, nullptr);
            SendMessageW(g_panes[i].hPathEdit, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
            SetWindowSubclass(g_panes[i].hPathEdit, PathEditProc, pathId, 0);

            g_panes[i].hListView = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS,
                0, 0, 100, 100, hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(listId)), g_hInst, nullptr);
            ListView_SetExtendedListViewStyle(g_panes[i].hListView,
                LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
            ListView_SetImageList(g_panes[i].hListView, g_hSysImageListSmall, LVSIL_SMALL);
            if (g_hSysImageListLarge)
                ListView_SetImageList(g_panes[i].hListView, g_hSysImageListLarge, LVSIL_NORMAL);
            SendMessageW(g_panes[i].hListView, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);

            for (int c = 0; c < 4; ++c) {
                LVCOLUMNW lvc{};
                lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
                lvc.pszText = const_cast<LPWSTR>(colNames[c]);
                lvc.cx = colWidths[c];
                lvc.fmt = colFmts[c];
                ListView_InsertColumn(g_panes[i].hListView, c, &lvc);
            }
        }
        if (!SetListViewMode(g_viewMode)) {
            g_viewMode = LV_VIEW_DETAILS;
            for (PaneState& pane : g_panes) ListView_SetView(pane.hListView, LV_VIEW_DETAILS);
        }

        for (int i = 0; i < 2; ++i) {
            g_hPreviewLabel[i] = CreateWindowW(L"STATIC", L"Xem trước tệp",
                WS_CHILD | SS_LEFT | SS_CENTERIMAGE, 0, 0, 100, 22,
                hWnd, nullptr, g_hInst, nullptr);
            SendMessageW(g_hPreviewLabel[i], WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
            g_hPreviewText[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"Chọn một tệp để xem trước.",
                WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL,
                0, 0, 100, 100, hWnd, nullptr, g_hInst, nullptr);
            SendMessageW(g_hPreviewText[i], WM_SETFONT, reinterpret_cast<WPARAM>(g_hMonoFont), TRUE);
        }

        // 3. Thanh trạng thái & Thanh phím chức năng
        g_hStatusBar = CreateWindowExW(WS_EX_STATICEDGE, L"STATIC", L"",
            WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE, 0, 0, 100, 24,
            hWnd, reinterpret_cast<HMENU>(ID_STATUS_BAR), g_hInst, nullptr);
        SendMessageW(g_hStatusBar, WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);

        const wchar_t* btnLabels[] = {
            L"F2 Đổi tên", L"F3 Tìm kiếm", L"F4 Sửa", L"F5 Chép", L"F6 Di chuyển",
            L"F7 Thư mục mới", L"F8 Xóa", L"F9 Dán", L"F10 Lịch sử", L"Alt+T Cây"
        };
        const int btnIds[] = {
            ID_BTN_F2, ID_BTN_F3, ID_BTN_F4, ID_BTN_F5, ID_BTN_F6,
            ID_BTN_F7, ID_BTN_F8, ID_BTN_F9, ID_VIEW_HISTORY, ID_BTN_TREE
        };
        for (int i = 0; i < static_cast<int>(_countof(g_hFuncBtns)); ++i) {
            g_hFuncBtns[i] = CreateWindowW(L"BUTTON", btnLabels[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                0, 0, 100, 30, hWnd, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(btnIds[i])), g_hInst, nullptr);
            SendMessageW(g_hFuncBtns[i], WM_SETFONT, reinterpret_cast<WPARAM>(g_hUIFont), TRUE);
        }

        InitFolderTree();
        wchar_t initialRoot[] = { L'C', L':', L'\\', L'\0' };
        if (!(driveMask & (1u << 2))) {
            for (int i = 0; i < 26; ++i) {
                if (driveMask & (1u << i)) {
                    initialRoot[0] = static_cast<wchar_t>(L'A' + i);
                    break;
                }
            }
        }
        for (int i = 0; i < 2; ++i) {
            const bool restored = !g_panes[i].currentDir.empty();
            const std::wstring& startupDir = restored ? g_panes[i].currentDir : initialRoot;
            LoadDirectory(i, startupDir, i == 0, !restored);
        }
        RefreshHistoryList();
        UpdateLocalizedControls();
        ApplyTheme();
        SetFocus(g_panes[0].hListView);
        return 0;
    }

    case WM_SIZE: {
        RECT rc{};
        GetClientRect(hWnd, &rc);
        LayoutControls(rc.right, rc.bottom);
        return 0;
    }

    case WM_SETCURSOR: {
        if (LOWORD(lParam) == HTCLIENT) {
            POINT pt{};
            GetCursorPos(&pt);
            ScreenToClient(hWnd, &pt);
            RECT rcTree{}, rcLeft{};
            GetWindowRect(g_hTreeView, &rcTree);
            MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcTree), 2);
            GetWindowRect(g_panes[0].hListView, &rcLeft);
            MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcLeft), 2);
            if (g_showPreview) {
                for (HWND previewLabel : g_hPreviewLabel) {
                    RECT rcPreview{};
                    GetWindowRect(previewLabel, &rcPreview);
                    MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcPreview), 2);
                    if (pt.x >= rcPreview.left && pt.x <= rcPreview.right &&
                        abs(pt.y - (rcPreview.top - 3)) <= 4) {
                        SetCursor(LoadCursorW(nullptr, IDC_SIZENS));
                        return TRUE;
                    }
                }
            }

            if ((g_showTree && abs(pt.x - rcTree.right) <= 6) || abs(pt.x - rcLeft.right) <= 6) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                return TRUE;
            }
        }
        break;
    }

    case WM_LBUTTONDOWN: {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        RECT rcTree{}, rcLeft{};
        GetWindowRect(g_hTreeView, &rcTree);
        MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcTree), 2);
        GetWindowRect(g_panes[0].hListView, &rcLeft);
        MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcLeft), 2);

        bool previewSplitterHit = false;
        if (g_showPreview) {
            for (HWND previewLabel : g_hPreviewLabel) {
                RECT rcPreview{};
                GetWindowRect(previewLabel, &rcPreview);
                MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcPreview), 2);
                if (x >= rcPreview.left && x <= rcPreview.right &&
                    abs(y - (rcPreview.top - 3)) <= 4) {
                    previewSplitterHit = true;
                    break;
                }
            }
        }
        if (previewSplitterHit) {
            g_draggingSplitter = 3;
            SetCapture(hWnd);
        } else if (g_showTree && abs(x - rcTree.right) <= 6) {
            g_draggingSplitter = 1;
            SetCapture(hWnd);
        } else if (abs(x - rcLeft.right) <= 6) {
            g_draggingSplitter = 2;
            SetCapture(hWnd);
        }
        return 0;
    }

    case WM_MOUSEMOVE: {
        if (g_draggingSplitter != 0) {
            RECT rc{};
            GetClientRect(hWnd, &rc);
            int x = static_cast<short>(LOWORD(lParam));
            if (g_draggingSplitter == 1 && rc.right > 0) {
                g_treeRatio = static_cast<float>(x) / rc.right;
            } else if (g_draggingSplitter == 2) {
                RECT rcLeft{};
                GetWindowRect(g_panes[0].hListView, &rcLeft);
                MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcLeft), 2);
                int panesTotal = rc.right - rcLeft.left;
                if (panesTotal > 0) {
                    g_paneSplitRatio = static_cast<float>(x - rcLeft.left) / panesTotal;
                }
            } else if (g_draggingSplitter == 3) {
                RECT rcList{};
                GetWindowRect(g_panes[0].hListView, &rcList);
                MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&rcList), 2);
                const int contentBottom = rc.bottom - 24 - 30;
                const int available = contentBottom - rcList.top - 27;
                if (available > 0) {
                    const int previewHeight = contentBottom - (static_cast<short>(HIWORD(lParam)) + 5 + 22);
                    g_previewRatio = (std::clamp)(static_cast<float>(previewHeight) / available, 0.15f, 0.80f);
                }
            }
            LayoutControls(rc.right, rc.bottom);
        }
        return 0;
    }

    case WM_LBUTTONUP: {
        if (g_draggingSplitter != 0) {
            g_draggingSplitter = 0;
            ReleaseCapture();
        }
        return 0;
    }

    case WM_MEASUREITEM:
        if (MeasureMenuItem(hWnd, reinterpret_cast<MEASUREITEMSTRUCT*>(lParam))) return TRUE;
        break;

    case WM_DRAWITEM: {
        const auto* draw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (DrawButtonItem(draw) || DrawMenuItem(draw)) return TRUE;
        break;
    }

    case WM_COMMAND: {
        if (LOWORD(wParam) == ID_HISTORY_LIST && HIWORD(wParam) == LBN_DBLCLK) {
            NavigateToHistorySelection();
            return 0;
        }
        HandleCommand(LOWORD(wParam));
        return 0;
    }

    case WM_ERASEBKGND: {
        RECT rc{};
        GetClientRect(hWnd, &rc);
        HDC dc = reinterpret_cast<HDC>(wParam);
        FillRect(dc, &rc, g_hWindowBrush);
        if (g_showPreview) {
            HPEN pen = CreatePen(PS_SOLID, 1, g_darkMode ? RGB(75, 75, 75) : RGB(170, 170, 170));
            HGDIOBJ oldPen = SelectObject(dc, pen);
            for (HWND previewLabel : g_hPreviewLabel) {
                RECT preview{};
                GetWindowRect(previewLabel, &preview);
                MapWindowPoints(HWND_DESKTOP, hWnd, reinterpret_cast<LPPOINT>(&preview), 2);
                MoveToEx(dc, preview.left, preview.top - 3, nullptr);
                LineTo(dc, preview.right, preview.top - 3);
            }
            SelectObject(dc, oldPen);
            DeleteObject(pen);
        }
        return 1;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, g_darkMode ? RGB(235, 235, 235) : GetSysColor(COLOR_WINDOWTEXT));
        SetBkMode(dc, OPAQUE);
        if (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX)
            SetBkColor(dc, g_darkMode ? RGB(37, 37, 38) : GetSysColor(COLOR_WINDOW));
        else
            SetBkColor(dc, g_darkMode ? RGB(30, 30, 30) : GetSysColor(COLOR_BTNFACE));
        return reinterpret_cast<LRESULT>(
            (msg == WM_CTLCOLOREDIT || msg == WM_CTLCOLORLISTBOX) ? g_hControlBrush : g_hWindowBrush);
    }

    case WM_NOTIFY: {
        auto* nmhdr = reinterpret_cast<NMHDR*>(lParam);

        // Xử lý Virtual ListView (LVS_OWNERDATA)
        if (nmhdr->idFrom == ID_LEFT_LIST || nmhdr->idFrom == ID_RIGHT_LIST) {
            int paneIdx = (nmhdr->idFrom == ID_LEFT_LIST) ? 0 : 1;
            PaneState& pane = g_panes[paneIdx];

            if (g_darkMode && nmhdr->code == NM_CUSTOMDRAW) {
                auto* draw = reinterpret_cast<NMLVCUSTOMDRAW*>(lParam);
                if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    const bool selected = (ListView_GetItemState(pane.hListView,
                        static_cast<int>(draw->nmcd.dwItemSpec), LVIS_SELECTED) & LVIS_SELECTED) != 0;
                    draw->clrText = RGB(235, 235, 235);
                    draw->clrTextBk = selected ? RGB(45, 85, 130) : RGB(37, 37, 38);
                    return CDRF_NEWFONT;
                }
            }
            if (nmhdr->code == LVN_ODFINDITEMW) {
                const auto* find = reinterpret_cast<NMLVFINDITEMW*>(lParam);
                const wchar_t* prefix = find->lvfi.psz;
                const int itemCount = static_cast<int>(pane.entries.size());
                if (!(find->lvfi.flags & LVFI_STRING) || !prefix || itemCount == 0) return -1;

                const size_t prefixLength = wcslen(prefix);
                if (prefixLength == 0) return -1;
                const int start = find->iStart >= 0 ? find->iStart % itemCount : 0;
                for (int offset = 0; offset < itemCount; ++offset) {
                    const int index = (start + offset) % itemCount;
                    const std::wstring& name = pane.entries[index].name;
                    if (name.size() >= prefixLength &&
                        CompareStringOrdinal(name.c_str(), static_cast<int>(prefixLength),
                            prefix, static_cast<int>(prefixLength), TRUE) == CSTR_EQUAL) {
                        return index;
                    }
                }
                return -1;
            } else if (nmhdr->code == LVN_GETDISPINFOW) {
                auto* disp = reinterpret_cast<NMLVDISPINFOW*>(lParam);
                int idx = disp->item.iItem;
                if (idx >= 0 && idx < static_cast<int>(pane.entries.size())) {
                    const FileEntry& entry = pane.entries[idx];
                    if (disp->item.mask & LVIF_TEXT) {
                        static thread_local std::wstring cellBuf;
                        switch (disp->item.iSubItem) {
                        case 0: cellBuf = entry.name; break;
                        case 1: cellBuf = entry.isDirectory ? L"<DIR>" : entry.ext; break;
                        case 2: cellBuf = entry.isDirectory ? L"" : FormatSize(entry.size); break;
                        case 3: cellBuf = entry.isParentLink ? L"" : FormatFileTime(entry.lastWriteTime); break;
                        }
                        wcsncpy_s(disp->item.pszText, disp->item.cchTextMax, cellBuf.c_str(), _TRUNCATE);
                    }
                    if (disp->item.mask & LVIF_IMAGE) {
                        disp->item.iImage = GetCachedIconIndex(entry, pane.currentDir);
                    }
                }
                return 0;
            }
            if (nmhdr->code == NM_SETFOCUS) {
                g_activePane = paneIdx;
                UpdateStatusBar();
                UpdatePreview(paneIdx);
                RefreshHistoryList();
            } else if (nmhdr->code == LVN_ITEMCHANGED) {
                if (g_activePane == paneIdx) UpdateStatusBar();
                UpdatePreview(paneIdx);
            } else if (nmhdr->code == NM_DBLCLK) {
                auto* lpnmitem = reinterpret_cast<NMITEMACTIVATE*>(lParam);
                ActivateItem(paneIdx, lpnmitem->iItem);
            } else if (nmhdr->code == NM_RCLICK) {
                auto* item = reinterpret_cast<NMITEMACTIVATE*>(lParam);
                DWORD mousePos = GetMessagePos();
                POINT screenPoint{
                    static_cast<short>(LOWORD(mousePos)),
                    static_cast<short>(HIWORD(mousePos))
                };
                if (item->iItem >= 0) ShowListContextMenu(paneIdx, item->iItem, screenPoint);
                else ShowEmptyListContextMenu(paneIdx, screenPoint);
            } else if (nmhdr->code == LVN_COLUMNCLICK) {
                auto* lpnmlv = reinterpret_cast<NMLISTVIEW*>(lParam);
                if (pane.sortColumn == lpnmlv->iSubItem) pane.sortAscending = !pane.sortAscending;
                else { pane.sortColumn = lpnmlv->iSubItem; pane.sortAscending = true; }
                SortPaneEntries(pane);
                InvalidateRect(pane.hListView, nullptr, TRUE);
            } else if (nmhdr->code == LVN_BEGINDRAG) {
                auto* drag = reinterpret_cast<NMLISTVIEW*>(lParam);
                g_activePane = paneIdx;
                if (drag->iItem >= 0 && drag->iItem < static_cast<int>(pane.entries.size()) &&
                    !(ListView_GetItemState(pane.hListView, drag->iItem, LVIS_SELECTED) & LVIS_SELECTED)) {
                    ListView_SetItemState(pane.hListView, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
                    ListView_SetItemState(pane.hListView, drag->iItem, LVIS_SELECTED | LVIS_FOCUSED,
                        LVIS_SELECTED | LVIS_FOCUSED);
                }
                auto paths = GetSelectedPaths(paneIdx);
                if (!paths.empty()) {
                    // Ra ngoài mặc định là sao chép; giữ Shift để di chuyển
                    const DWORD preferredEffect = (GetKeyState(VK_SHIFT) & 0x8000)
                        ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
                    auto* data = new HDropDataObject(std::move(paths), preferredEffect);
                    auto* source = new FileDragSource();
                    DWORD effect = DROPEFFECT_NONE;
                    g_dragSourcePane = paneIdx;
                    DoDragDrop(data, source, DROPEFFECT_COPY | DROPEFFECT_MOVE, &effect);
                    g_dragSourcePane = -1;
                    data->Release();
                    source->Release();
                    if (effect != DROPEFFECT_NONE) {
                        // Thả vào ứng dụng khác có thể đã di chuyển tệp: nạp lại cả hai khung
                        LoadDirectory(0, g_panes[0].currentDir, false, false);
                        LoadDirectory(1, g_panes[1].currentDir, false, false);
                    }
                }
            } else if (nmhdr->code == LVN_KEYDOWN) {
                auto* kd = reinterpret_cast<NMLVKEYDOWN*>(lParam);
                if (kd->wVKey == VK_RETURN) {
                    int sel = ListView_GetNextItem(pane.hListView, -1, LVNI_FOCUSED);
                    ActivateItem(paneIdx, sel);
                } else if (kd->wVKey == VK_BACK) {
                    if (!pane.entries.empty() && pane.entries[0].isParentLink) {
                        ActivateItem(paneIdx, 0);
                    }
                }
            }
        }

        // Xử lý Cây thư mục (Lazy Loading + Sync)
        if (nmhdr->idFrom == ID_TREE_VIEW) {
            if (g_darkMode && nmhdr->code == NM_CUSTOMDRAW) {
                auto* draw = reinterpret_cast<NMTVCUSTOMDRAW*>(lParam);
                if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
                if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
                    const bool selected = (draw->nmcd.uItemState & CDIS_SELECTED) != 0;
                    draw->clrText = RGB(235, 235, 235);
                    draw->clrTextBk = selected ? RGB(45, 85, 130) : RGB(37, 37, 38);
                    return CDRF_NEWFONT;
                }
            } else if (nmhdr->code == NM_RCLICK) {
                DWORD mousePos = GetMessagePos();
                POINT screenPoint{
                    static_cast<short>(LOWORD(mousePos)),
                    static_cast<short>(HIWORD(mousePos))
                };
                POINT clientPoint = screenPoint;
                ScreenToClient(g_hTreeView, &clientPoint);
                TVHITTESTINFO hit{};
                hit.pt = clientPoint;
                ShowTreeContextMenu(TreeView_HitTest(g_hTreeView, &hit), screenPoint);
            } else if (nmhdr->code == TVN_BEGINDRAGW) {
                // Kéo một nhánh ở cây thư mục thả vào khung duyệt, Explorer hoặc ứng dụng khác
                auto* drag = reinterpret_cast<NMTREEVIEWW*>(lParam);
                TVITEMW info{};
                info.mask = TVIF_PARAM;
                info.hItem = drag->itemNew.hItem;
                if (TreeView_GetItem(g_hTreeView, &info) && info.lParam) {
                    const auto* node = reinterpret_cast<TreeNodeData*>(info.lParam);
                    // Bỏ qua This PC và thư mục gốc ổ đĩa (C:\, D:\...)
                    if (node->fullPath.size() > 3) {
                        const DWORD preferredEffect = (GetKeyState(VK_SHIFT) & 0x8000)
                            ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
                        std::vector<std::wstring> paths{ RemoveTrailingSlash(node->fullPath) };
                        auto* data = new HDropDataObject(std::move(paths), preferredEffect);
                        auto* source = new FileDragSource();
                        DWORD effect = DROPEFFECT_NONE;
                        g_dragSourcePane = -1;
                        DoDragDrop(data, source, DROPEFFECT_COPY | DROPEFFECT_MOVE, &effect);
                        g_dragSourcePane = -1;
                        data->Release();
                        source->Release();
                        if (effect != DROPEFFECT_NONE) {
                            LoadDirectory(0, g_panes[0].currentDir, false, false);
                            LoadDirectory(1, g_panes[1].currentDir, false, false);
                        }
                    }
                }
            } else if (nmhdr->code == TVN_ITEMEXPANDINGW) {
                auto* pnmtv = reinterpret_cast<NMTREEVIEWW*>(lParam);
                if (pnmtv->action == TVE_EXPAND) {
                    PopulateTreeChildren(pnmtv->itemNew.hItem);
                }
            } else if (nmhdr->code == TVN_SELCHANGEDW) {
                auto* pnmtv = reinterpret_cast<NMTREEVIEWW*>(lParam);
                if (pnmtv->action == TVC_BYMOUSE || pnmtv->action == TVC_BYKEYBOARD) {
                    auto* data = reinterpret_cast<TreeNodeData*>(pnmtv->itemNew.lParam);
                    if (data) {
                        if (data->isThisPc)
                            TreeView_Expand(g_hTreeView, pnmtv->itemNew.hItem, TVE_EXPAND);
                        else
                            LoadDirectory(g_activePane, data->fullPath, false);
                    }
                }
            }
        }
        break;
    }

    case WM_CLOSE:
        {
            std::wstring saveError;
            if (!SaveAppSettings(saveError)) {
                const std::wstring message =
                    UiText(L"Không thể lưu lịch sử và cài đặt thư mục. Kiểm tra quyền ghi vào thư mục Local AppData.\r\nChi tiết: ",
                        L"Could not save folder history and settings. Check write access to Local AppData.\r\nDetails: ") +
                    saveError;
                MessageBoxW(hWnd, message.c_str(),
                    UiText(L"Lỗi lưu cài đặt", L"Settings save error"), MB_ICONERROR);
            }
        }
        DestroyWindow(hWnd);
        return 0;

    case WM_DESTROY:
        RevokeDropTargets();
        if (HMENU menu = GetMenu(hWnd)) {
            FreeMenuDrawData(menu);
            DestroyMenu(menu);
            SetMenu(hWnd, nullptr);
        }
        DeleteObject(g_hUIFont);
        DeleteObject(g_hMonoFont);
        if (g_hWindowBrush) DeleteObject(g_hWindowBrush);
        if (g_hControlBrush) DeleteObject(g_hControlBrush);
        if (g_hMenuBrush) DeleteObject(g_hMenuBrush);
        if (g_hButtonBrush) DeleteObject(g_hButtonBrush);
        if (g_hButtonBorderBrush) DeleteObject(g_hButtonBorderBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

// ============================================================================
// Điểm khởi chạy chính (WinMain)
// ============================================================================
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    g_hInst = hInstance;
    const HRESULT oleResult = OleInitialize(nullptr);
    if (FAILED(oleResult)) {
        MessageBoxW(nullptr, L"Could not initialize OLE drag and drop.", L"xFile", MB_ICONERROR);
        return 1;
    }

    INITCOMMONCONTROLSEX icex{ sizeof(icex), ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES };
    InitCommonControlsEx(&icex);

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = MainWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"xFileMainWindowClass";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON),
        IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR | LR_SHARED));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON),
        IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR | LR_SHARED));
    RegisterClassExW(&wc);

    g_hMainWnd = CreateWindowExW(0, wc.lpszClassName, L"xFile - Trình quản lý & đọc tệp tin gọn nhẹ",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1280, 760,
        nullptr, nullptr, hInstance, nullptr);
    if (!g_hMainWnd) {
        OleUninitialize();
        return 1;
    }

    ShowWindow(g_hMainWnd, nCmdShow);
    UpdateWindow(g_hMainWnd);
    if (!g_startupRestoreWarning.empty()) {
        MessageBoxW(g_hMainWnd, g_startupRestoreWarning.c_str(),
            UiText(L"Không thể khôi phục", L"Restore warning"), MB_ICONWARNING);
    }
    RegisterDropTargets();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        // Bắt phím tắt toàn cục (Tab, Ctrl+D/L/G/O, Alt+X/T, F2..F10)
        if (msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN) {
            const bool controlPressed = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool altPressed = (GetKeyState(VK_MENU) & 0x8000) != 0;
            if (msg.message == WM_SYSKEYDOWN && altPressed && !controlPressed && msg.wParam == 'X') {
                HandleCommand(ID_MENU_EXIT);
                continue;
            }
            if (msg.message == WM_KEYDOWN && controlPressed && !altPressed) {
                switch (msg.wParam) {
                case 'D':
                    HandleCommand(ID_VIEW_DETAILS);
                    continue;
                case 'L':
                    HandleCommand(ID_VIEW_LIST);
                    continue;
                case 'G':
                    HandleCommand(ID_VIEW_GRID);
                    continue;
                case 'O':
                    HandleCommand(ID_CTX_OPEN);
                    continue;
                case 'C': {
                    const int focusPane = FocusedPaneIndex();
                    if (focusPane >= 0) {
                        CopySelectionToCopyBuffer(focusPane, false);
                        continue;
                    }
                    break;
                }
                case 'X': {
                    const int focusPane = FocusedPaneIndex();
                    if (focusPane >= 0) {
                        CopySelectionToCopyBuffer(focusPane, true);
                        continue;
                    }
                    break;
                }
                case 'V': {
                    const int focusPane = FocusedPaneIndex();
                    if (focusPane >= 0) {
                        PasteIntoPane(focusPane);
                        continue;
                    }
                    break;
                }
                }
            }
            if (msg.wParam == VK_TAB && (GetFocus() == g_panes[0].hListView || GetFocus() == g_panes[1].hListView)) {
                g_activePane = 1 - g_activePane;
                SetFocus(g_panes[g_activePane].hListView);
                UpdateStatusBar();
                continue;
            }
            if (msg.wParam == VK_F1) { HandleCommand(ID_MENU_ABOUT); continue; }
            if (msg.wParam == VK_F2) { HandleCommand(ID_BTN_F2); continue; }
            if (msg.wParam == VK_F3) { HandleCommand(ID_BTN_F3); continue; }
            if (msg.wParam == VK_F4) { HandleCommand(ID_BTN_F4); continue; }
            if (msg.wParam == VK_F5) { HandleCommand(ID_BTN_F5); continue; }
            if (msg.wParam == VK_F6) { HandleCommand(ID_BTN_F6); continue; }
            if (msg.wParam == VK_F7) { HandleCommand(ID_BTN_F7); continue; }
            if (msg.wParam == VK_F8 || msg.wParam == VK_DELETE) {
                if (GetFocus() == g_panes[0].hListView || GetFocus() == g_panes[1].hListView) {
                    HandleCommand(ID_BTN_F8);
                    continue;
                }
            }
            if (msg.wParam == VK_F9) { HandleCommand(ID_BTN_F9); continue; }
            if (msg.wParam == VK_F10) { HandleCommand(ID_VIEW_HISTORY); continue; }
            if (msg.message == WM_SYSKEYDOWN && altPressed && !controlPressed && msg.wParam == VK_UP) {
                NavigateUp(g_activePane);
                continue;
            }
            if (msg.message == WM_SYSKEYDOWN && (msg.wParam == 'T' || msg.wParam == 't')) {
                HandleCommand(ID_BTN_TREE);
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    OleUninitialize();
    return static_cast<int>(msg.wParam);
}