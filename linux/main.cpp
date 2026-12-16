// ============================================================================
// xFile cho Ubuntu/Linux - bản port GTK3 của ứng dụng Win32 gốc.
//
// Bố cục: cây thư mục bên trái + 2 khung duyệt tệp độc lập, thanh đường dẫn gõ
// được, kéo thả giữa hai khung (và sang Nautilus/ứng dụng khác qua text/uri-list),
// Ctrl+C / Ctrl+X / Ctrl+V, dán tại chỗ tự thêm " - Copy", phím F1..F9.
//
// Build: xem CMakeLists.txt và build.sh (cần libgtk-3-dev).
// ============================================================================
#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <glib/gstdio.h>
#include <gio/gio.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Cột của model danh sách tệp
// ---------------------------------------------------------------------------
enum ListColumn {
    COL_NAME = 0,
    COL_SIZE_TEXT,
    COL_DATE_TEXT,
    COL_SIZE,
    COL_MTIME,
    COL_IS_DIR,
    COL_PATH,
    COL_COUNT
};

enum TreeColumn {
    TREE_LABEL = 0,
    TREE_PATH,
    TREE_LOADED,
    TREE_COUNT
};

struct Pane {
    GtkWidget* list = nullptr;       // GtkTreeView
    GtkListStore* store = nullptr;   // GtkListStore
    GtkWidget* pathEntry = nullptr;  // GtkEntry
    std::string dir;
};

Pane g_panes[2];
int g_activePane = 0;
int g_dragSourcePane = -1;  // 0/1: khung danh sách đang kéo, -1: Cây hoặc ứng dụng khác

GtkWidget* g_window = nullptr;
GtkWidget* g_status = nullptr;
GtkWidget* g_tree = nullptr;       // GtkTreeView cây thư mục
GtkTreeStore* g_treeStore = nullptr;  // GtkTreeStore

std::vector<std::string> g_copyBuffer;
bool g_copyIsCut = false;

std::string g_dropTargetDir;  // thư mục đích khi kéo lên một hàng thư mục
std::string g_treeDropDir;    // thư mục đích khi kéo lên một nhánh ở Cây
std::string g_ctxPath;        // đường dẫn của mục được chuột phải
int g_ctxPane = 0;

// ---------------------------------------------------------------------------
// Tiện ích chuỗi / đường dẫn
// ---------------------------------------------------------------------------
std::string EnsureSlash(const std::string& path) {
    if (path.empty()) return path;
    if (path.back() != '/') return path + '/';
    return path;
}

std::string RemoveTrailingSlash(const std::string& path) {
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    return p;
}

std::string ParentDir(const std::string& path) {
    const std::string p = RemoveTrailingSlash(path);
    if (p == "/") return "/";
    const size_t slash = p.find_last_of('/');
    if (slash == std::string::npos || slash == 0) return "/";
    return p.substr(0, slash);
}

std::string BaseName(const std::string& path) {
    const std::string p = RemoveTrailingSlash(path);
    if (p == "/") return "/";
    const size_t slash = p.find_last_of('/');
    return slash == std::string::npos ? p : p.substr(slash + 1);
}

bool PathExists(const std::string& path) {
    return !path.empty() && g_file_test(path.c_str(), G_FILE_TEST_EXISTS);
}

bool IsDirectory(const std::string& path) {
    return g_file_test(path.c_str(), G_FILE_TEST_IS_DIR) != FALSE;
}

std::string FormatSize(uint64_t bytes) {
    const char* units[] = { "B", "KB", "MB", "GB", "TB" };
    int unit = 0;
    double value = static_cast<double>(bytes);
    while (value >= 1024.0 && unit < 4) {
        value /= 1024.0;
        ++unit;
    }
    char buf[64];
    if (unit == 0)
        std::snprintf(buf, sizeof(buf), "%llu B", static_cast<unsigned long long>(bytes));
    else
        std::snprintf(buf, sizeof(buf), "%.1f %s", value, units[unit]);
    return buf;
}

void LocalTime(time_t when, struct tm* out) {
#ifdef _WIN32
    localtime_s(out, &when);
#else
    localtime_r(&when, out);
#endif
}

std::string FormatTime(time_t when) {
    if (when == 0) return "";
    struct tm tmLocal {};
    LocalTime(when, &tmLocal);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%d/%m/%Y %H:%M", &tmLocal);
    return buf;
}

std::string ToLower(const std::string& text) {
    std::string result = text;
    for (char& c : result) c = static_cast<char>(g_ascii_tolower(c));
    return result;
}

bool ContainsIgnoreCase(const std::string& text, const std::string& query) {
    if (query.empty()) return true;
    return ToLower(text).find(ToLower(query)) != std::string::npos;
}

void ShowError(const std::string& message) {
    GtkWidget* dialog = gtk_message_dialog_new(GTK_WINDOW(g_window), GTK_DIALOG_MODAL,
        GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s", message.c_str());
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

void ShowInfo(const std::string& message, const char* title = "xFile") {
    GtkWidget* dialog = gtk_message_dialog_new(GTK_WINDOW(g_window), GTK_DIALOG_MODAL,
        GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", message.c_str());
    gtk_window_set_title(GTK_WINDOW(dialog), title);
    gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
}

bool PromptText(const char* title, const char* label, std::string& value) {
    GtkWidget* dialog = gtk_dialog_new_with_buttons(title, GTK_WINDOW(g_window),
        GTK_DIALOG_MODAL, "_Cancel", GTK_RESPONSE_CANCEL, "_OK", GTK_RESPONSE_OK, nullptr);
    GtkWidget* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
    GtkWidget* labelWidget = gtk_label_new(label);
    GtkWidget* entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(entry), value.c_str());
    gtk_entry_set_activates_default(GTK_ENTRY(entry), TRUE);
    gtk_widget_set_margin_start(labelWidget, 12);
    gtk_widget_set_margin_end(labelWidget, 12);
    gtk_widget_set_margin_start(entry, 12);
    gtk_widget_set_margin_end(entry, 12);
    gtk_box_pack_start(GTK_BOX(content), labelWidget, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(content), entry, FALSE, FALSE, 6);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_OK);
    gtk_widget_show_all(dialog);

    bool accepted = false;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_OK) {
        const gchar* text = gtk_entry_get_text(GTK_ENTRY(entry));
        if (text && *text) {
            value = text;
            accepted = true;
        }
    }
    gtk_widget_destroy(dialog);
    return accepted;
}

// ---------------------------------------------------------------------------
// Thao tác tệp (GIO)
// ---------------------------------------------------------------------------
bool CopyRecursive(const std::string& source, const std::string& target, std::string& error) {
    if (IsDirectory(source)) {
        if (g_mkdir_with_parents(target.c_str(), 0755) != 0 && !IsDirectory(target)) {
            error = "Cannot create folder: " + target;
            return false;
        }
        GError* dirError = nullptr;
        GDir* dir = g_dir_open(source.c_str(), 0, &dirError);
        if (!dir) {
            error = dirError ? dirError->message : ("Cannot read folder: " + source);
            if (dirError) g_error_free(dirError);
            return false;
        }
        bool ok = true;
        const gchar* name = nullptr;
        while ((name = g_dir_read_name(dir)) != nullptr) {
            if (!CopyRecursive(EnsureSlash(source) + name, EnsureSlash(target) + name, error)) {
                ok = false;
                break;
            }
        }
        g_dir_close(dir);
        return ok;
    }

    GFile* sourceFile = g_file_new_for_path(source.c_str());
    GFile* targetFile = g_file_new_for_path(target.c_str());
    GError* copyError = nullptr;
    const gboolean copied = g_file_copy(sourceFile, targetFile, G_FILE_COPY_OVERWRITE,
        nullptr, nullptr, nullptr, &copyError);
    if (!copied) {
        error = copyError ? copyError->message : ("Cannot copy: " + source);
        if (copyError) g_error_free(copyError);
    }
    g_object_unref(sourceFile);
    g_object_unref(targetFile);
    return copied != FALSE;
}

bool DeleteRecursive(const std::string& path, bool toTrash, std::string& error) {
    if (toTrash) {
        GFile* file = g_file_new_for_path(path.c_str());
        GError* trashError = nullptr;
        const gboolean trashed = g_file_trash(file, nullptr, &trashError);
        if (!trashed) {
            error = trashError ? trashError->message : ("Cannot move to trash: " + path);
            if (trashError) g_error_free(trashError);
        }
        g_object_unref(file);
        return trashed != FALSE;
    }

    if (IsDirectory(path)) {
        GError* dirError = nullptr;
        GDir* dir = g_dir_open(path.c_str(), 0, &dirError);
        if (dir) {
            bool ok = true;
            const gchar* name = nullptr;
            while ((name = g_dir_read_name(dir)) != nullptr) {
                if (!DeleteRecursive(EnsureSlash(path) + name, false, error)) {
                    ok = false;
                    break;
                }
            }
            g_dir_close(dir);
            if (!ok) return false;
        } else if (dirError) {
            g_error_free(dirError);
        }
        if (g_rmdir(path.c_str()) != 0) {
            error = "Cannot remove folder: " + path;
            return false;
        }
        return true;
    }

    if (g_remove(path.c_str()) != 0) {
        error = "Cannot remove file: " + path;
        return false;
    }
    return true;
}

bool MoveItem(const std::string& source, const std::string& target, std::string& error) {
    GFile* sourceFile = g_file_new_for_path(source.c_str());
    GFile* targetFile = g_file_new_for_path(target.c_str());
    GError* moveError = nullptr;
    const gboolean moved = g_file_move(sourceFile, targetFile, G_FILE_COPY_OVERWRITE,
        nullptr, nullptr, nullptr, &moveError);
    if (!moved) {
        error = moveError ? moveError->message : ("Cannot move: " + source);
        if (moveError) g_error_free(moveError);
    }
    g_object_unref(sourceFile);
    g_object_unref(targetFile);
    return moved != FALSE;
}

// Tên đích không đè lên tệp có sẵn: "ten - Copy.ext", "ten - Copy (2).ext"...
std::string UniqueTargetPath(const std::string& destination, const std::string& fileName, bool isDir) {
    const std::string direct = EnsureSlash(destination) + fileName;
    if (!PathExists(direct)) return direct;

    std::string stem = fileName;
    std::string extension;
    if (!isDir) {
        const size_t dot = fileName.find_last_of('.');
        if (dot != std::string::npos && dot > 0) {
            stem = fileName.substr(0, dot);
            extension = fileName.substr(dot);
        }
    }
    const std::string prefix = EnsureSlash(destination) + stem + " - Copy";
    std::string candidate = prefix + extension;
    for (int attempt = 2; PathExists(candidate); ++attempt)
        candidate = prefix + " (" + std::to_string(attempt) + ")" + extension;
    return candidate;
}

// Đích thả trùng thư mục cha của mục, hoặc nằm trong chính thư mục nguồn: bỏ qua
bool IsSameDropLocation(const std::string& source, const std::string& destination) {
    const std::string src = RemoveTrailingSlash(source);
    const std::string dest = RemoveTrailingSlash(destination);
    if (RemoveTrailingSlash(ParentDir(src)) == dest) return true;
    if (dest.size() > src.size() && dest.compare(0, src.size(), src) == 0 &&
        dest[src.size()] == '/')
        return true;
    return false;
}

void CopyItemsToFolder(const std::vector<std::string>& sources, const std::string& destination) {
    std::string firstError;
    int failed = 0;
    for (const auto& source : sources) {
        if (IsSameDropLocation(source, destination)) continue;
        const std::string target = UniqueTargetPath(destination, BaseName(source), IsDirectory(source));
        std::string error;
        if (!CopyRecursive(source, target, error)) {
            ++failed;
            if (firstError.empty()) firstError = error;
        }
    }
    if (failed > 0) ShowError(firstError + (failed > 1 ? "\n(and other errors)" : ""));
}

void MoveItemsToFolder(const std::vector<std::string>& sources, const std::string& destination) {
    std::string firstError;
    int failed = 0;
    for (const auto& source : sources) {
        if (IsSameDropLocation(source, destination)) continue;
        const std::string target = UniqueTargetPath(destination, BaseName(source), IsDirectory(source));
        if (RemoveTrailingSlash(source) == RemoveTrailingSlash(target)) continue;
        std::string error;
        if (!MoveItem(source, target, error)) {
            ++failed;
            if (firstError.empty()) firstError = error;
        }
    }
    if (failed > 0) ShowError(firstError + (failed > 1 ? "\n(and other errors)" : ""));
}

// ---------------------------------------------------------------------------
// Sắp xếp danh sách tệp
// ---------------------------------------------------------------------------
gint SortByName(GtkTreeModel* model, GtkTreeIter* a, GtkTreeIter* b, gpointer) {
    gboolean dirA = FALSE, dirB = FALSE;
    gtk_tree_model_get(model, a, COL_IS_DIR, &dirA, -1);
    gtk_tree_model_get(model, b, COL_IS_DIR, &dirB, -1);
    if (dirA != dirB) return dirA ? -1 : 1;
    gchar* nameA = nullptr;
    gchar* nameB = nullptr;
    gtk_tree_model_get(model, a, COL_NAME, &nameA, -1);
    gtk_tree_model_get(model, b, COL_NAME, &nameB, -1);
    const gint result = g_ascii_strcasecmp(nameA ? nameA : "", nameB ? nameB : "");
    g_free(nameA);
    g_free(nameB);
    return result;
}

gint SortBySize(GtkTreeModel* model, GtkTreeIter* a, GtkTreeIter* b, gpointer) {
    gboolean dirA = FALSE, dirB = FALSE;
    gtk_tree_model_get(model, a, COL_IS_DIR, &dirA, -1);
    gtk_tree_model_get(model, b, COL_IS_DIR, &dirB, -1);
    if (dirA != dirB) return dirA ? -1 : 1;
    guint64 sizeA = 0, sizeB = 0;
    gtk_tree_model_get(model, a, COL_SIZE, &sizeA, -1);
    gtk_tree_model_get(model, b, COL_SIZE, &sizeB, -1);
    if (sizeA == sizeB) return 0;
    return sizeA < sizeB ? -1 : 1;
}

gint SortByTime(GtkTreeModel* model, GtkTreeIter* a, GtkTreeIter* b, gpointer) {
    gboolean dirA = FALSE, dirB = FALSE;
    gtk_tree_model_get(model, a, COL_IS_DIR, &dirA, -1);
    gtk_tree_model_get(model, b, COL_IS_DIR, &dirB, -1);
    if (dirA != dirB) return dirA ? -1 : 1;
    gint64 timeA = 0, timeB = 0;
    gtk_tree_model_get(model, a, COL_MTIME, &timeA, -1);
    gtk_tree_model_get(model, b, COL_MTIME, &timeB, -1);
    if (timeA == timeB) return 0;
    return timeA < timeB ? -1 : 1;
}

// ---------------------------------------------------------------------------
// Nạp danh sách và thanh trạng thái
// ---------------------------------------------------------------------------
void UpdateStatus() {
    const Pane& pane = g_panes[g_activePane];
    GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(pane.list));
    const gint selected = gtk_tree_selection_count_selected_rows(selection);
    const gint total = gtk_tree_model_iter_n_children(GTK_TREE_MODEL(pane.store), nullptr);

    gchar* text = g_strdup_printf("%s pane  |  %d selected / %d items  |  %s%s",
        g_activePane == 0 ? "Left" : "Right", selected, total, pane.dir.c_str(),
        g_copyBuffer.empty() ? "" : (g_copyIsCut ? "  |  Ctrl+V to move" : "  |  Ctrl+V to paste"));
    gtk_label_set_text(GTK_LABEL(g_status), text);
    g_free(text);
}

void ReloadPane(int paneIdx, const std::string& rawDir) {
    Pane& pane = g_panes[paneIdx];
    const std::string dir = EnsureSlash(rawDir);

    GError* dirError = nullptr;
    GDir* handle = g_dir_open(dir.c_str(), 0, &dirError);
    if (!handle) {
        ShowError(dirError ? dirError->message : ("Cannot open folder: " + dir));
        if (dirError) g_error_free(dirError);
        return;
    }

    pane.dir = dir;
    gtk_entry_set_text(GTK_ENTRY(pane.pathEntry), dir.c_str());
    gtk_list_store_clear(pane.store);

    // Mục ".." để lên thư mục cha
    if (RemoveTrailingSlash(dir) != "/") {
        GtkTreeIter iter;
        gtk_list_store_append(pane.store, &iter);
        gtk_list_store_set(pane.store, &iter,
            COL_NAME, "..", COL_SIZE_TEXT, "", COL_DATE_TEXT, "",
            COL_SIZE, static_cast<guint64>(0), COL_MTIME, static_cast<gint64>(0),
            COL_IS_DIR, TRUE, COL_PATH, (RemoveTrailingSlash(dir) + "/..").c_str(), -1);
    }

    const gchar* name = nullptr;
    while ((name = g_dir_read_name(handle)) != nullptr) {
        const std::string fullPath = dir + name;
        GStatBuf info {};
        if (g_stat(fullPath.c_str(), &info) != 0) continue;

        const bool isDir = S_ISDIR(info.st_mode) != 0;
        const guint64 size = isDir ? 0 : static_cast<guint64>(info.st_size);

        GtkTreeIter iter;
        gtk_list_store_append(pane.store, &iter);
        gtk_list_store_set(pane.store, &iter,
            COL_NAME, name,
            COL_SIZE_TEXT, isDir ? "<DIR>" : FormatSize(size).c_str(),
            COL_DATE_TEXT, FormatTime(info.st_mtime).c_str(),
            COL_SIZE, size,
            COL_MTIME, static_cast<gint64>(info.st_mtime),
            COL_IS_DIR, isDir,
            COL_PATH, fullPath.c_str(), -1);
    }
    g_dir_close(handle);

    GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(pane.list));
    gtk_tree_selection_unselect_all(selection);

    GtkTreeModel* model = GTK_TREE_MODEL(pane.store);
    GtkTreeIter firstIter;
    if (gtk_tree_model_get_iter_first(model, &firstIter)) {
        GtkTreePath* firstPath = gtk_tree_model_get_path(model, &firstIter);
        gtk_tree_selection_select_path(selection, firstPath);
        gtk_tree_view_set_cursor(GTK_TREE_VIEW(pane.list), firstPath, nullptr, FALSE);
        gtk_tree_path_free(firstPath);
    }
    UpdateStatus();
}

void ReloadBothPanes() {
    for (int i = 0; i < 2; ++i) {
        if (!g_panes[i].dir.empty()) ReloadPane(i, g_panes[i].dir);
    }
}

// ---------------------------------------------------------------------------
// Chọn mục và thao tác clipboard
// ---------------------------------------------------------------------------
std::vector<std::string> SelectedPaths(int paneIdx) {
    std::vector<std::string> paths;
    GtkTreeModel* model = GTK_TREE_MODEL(g_panes[paneIdx].store);
    GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(g_panes[paneIdx].list));
    GList* rows = gtk_tree_selection_get_selected_rows(selection, nullptr);
    for (GList* item = rows; item; item = item->next) {
        GtkTreeIter iter;
        if (!gtk_tree_model_get_iter(model, &iter, static_cast<GtkTreePath*>(item->data))) continue;
        gchar* path = nullptr;
        gchar* name = nullptr;
        gtk_tree_model_get(model, &iter, COL_PATH, &path, COL_NAME, &name, -1);
        if (path && name && std::strcmp(name, "..") != 0) paths.emplace_back(path);
        g_free(path);
        g_free(name);
    }
    g_list_free_full(rows, reinterpret_cast<GDestroyNotify>(gtk_tree_path_free));
    return paths;
}

std::string FocusedPath(int paneIdx) {
    GtkTreeView* view = GTK_TREE_VIEW(g_panes[paneIdx].list);
    GtkTreePath* path = nullptr;
    gtk_tree_view_get_cursor(view, &path, nullptr);
    if (!path) return std::string();

    std::string result;
    GtkTreeIter iter;
    if (gtk_tree_model_get_iter(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter, path)) {
        gchar* fullPath = nullptr;
        gchar* name = nullptr;
        gtk_tree_model_get(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter,
            COL_PATH, &fullPath, COL_NAME, &name, -1);
        if (fullPath && name && std::strcmp(name, "..") != 0) result = fullPath;
        g_free(fullPath);
        g_free(name);
    }
    gtk_tree_path_free(path);
    return result;
}

void CopySelection(int paneIdx, bool cut) {
    std::vector<std::string> paths = SelectedPaths(paneIdx);
    if (paths.empty()) return;
    g_copyBuffer = std::move(paths);
    g_copyIsCut = cut;
    UpdateStatus();
}

void PasteIntoDirectory(const std::string& rawDestination) {
    if (g_copyBuffer.empty()) {
        ShowInfo("Nothing to paste. Select items and press Ctrl+C (or F5) first.");
        return;
    }
    const std::string destination = EnsureSlash(rawDestination);

    std::vector<std::string> toFolder;
    std::vector<std::string> inPlace;
    for (const auto& source : g_copyBuffer) {
        if (!PathExists(source)) continue;
        const bool sameFolder =
            RemoveTrailingSlash(ParentDir(source)) == RemoveTrailingSlash(destination);
        if (sameFolder && g_copyIsCut) continue;  // cắt rồi dán lại chỗ cũ: không làm gì
        if (sameFolder) inPlace.push_back(source);
        else toFolder.push_back(source);
    }

    std::string firstError;
    int failed = 0;

    for (const auto& source : toFolder) {
        const std::string target = EnsureSlash(destination) + BaseName(source);
        std::string error;
        const bool ok = g_copyIsCut ? MoveItem(source, target, error)
                                    : CopyRecursive(source, target, error);
        if (!ok) {
            ++failed;
            if (firstError.empty()) firstError = error;
        }
    }

    // Dán tại chỗ: tạo bản sao với tên "... - Copy"
    for (const auto& source : inPlace) {
        const std::string target =
            UniqueTargetPath(destination, BaseName(source), IsDirectory(source));
        std::string error;
        if (!CopyRecursive(source, target, error)) {
            ++failed;
            if (firstError.empty()) firstError = error;
        }
    }

    if (g_copyIsCut) {
        g_copyBuffer.clear();
        g_copyIsCut = false;
    }
    if (failed > 0) ShowError(firstError);
    ReloadBothPanes();
    UpdateStatus();
}

// ---------------------------------------------------------------------------
// Thao tác trên mục
// ---------------------------------------------------------------------------
void OpenPath(const std::string& path) {
    if (IsDirectory(path)) {
        ReloadPane(g_activePane, path);
        return;
    }
    gchar* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    if (!uri) return;
    GError* error = nullptr;
    if (!gtk_show_uri_on_window(GTK_WINDOW(g_window), uri, GDK_CURRENT_TIME, &error)) {
        ShowError(error ? error->message : "Cannot open this file.");
        if (error) g_error_free(error);
    }
    g_free(uri);
}

void RenameFocused(int paneIdx) {
    const std::string path = FocusedPath(paneIdx);
    if (path.empty()) return;
    std::string newName = BaseName(path);
    if (!PromptText("Rename", "New name:", newName)) return;
    const std::string target = EnsureSlash(g_panes[paneIdx].dir) + newName;
    if (PathExists(target)) {
        ShowError("That name already exists.");
        return;
    }
    std::string error;
    if (!MoveItem(path, target, error)) ShowError(error);
    ReloadPane(paneIdx, g_panes[paneIdx].dir.empty() ? std::string("/") : g_panes[paneIdx].dir);
}

void CreateNewFolder(int paneIdx) {
    std::string name = "New Folder";
    if (!PromptText("New folder", "Folder name:", name)) return;
    const std::string path = EnsureSlash(g_panes[paneIdx].dir) + name;
    if (g_mkdir(path.c_str(), 0755) != 0) {
        ShowError("Cannot create folder (it may already exist): " + path);
        return;
    }
    ReloadPane(paneIdx, g_panes[paneIdx].dir);
}

void CreateNewFile(int paneIdx) {
    std::string name = "New file.txt";
    if (!PromptText("New file", "File name:", name)) return;
    const std::string path = EnsureSlash(g_panes[paneIdx].dir) + name;
    if (PathExists(path)) {
        ShowError("That file or folder already exists.");
        return;
    }
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        ShowError("Cannot create file: " + path);
        return;
    }
    file.close();
    ReloadPane(paneIdx, g_panes[paneIdx].dir);
}

void DeleteSelection(int paneIdx, bool permanent) {
    std::vector<std::string> paths = SelectedPaths(paneIdx);
    if (paths.empty()) return;

    std::string question = permanent ? "Delete permanently" : "Move to trash";
    question += " (" + std::to_string(paths.size()) + " item(s))?";
    GtkWidget* dialog = gtk_message_dialog_new(GTK_WINDOW(g_window), GTK_DIALOG_MODAL,
        GTK_MESSAGE_QUESTION, GTK_BUTTONS_YES_NO, "%s", question.c_str());
    const gint answer = gtk_dialog_run(GTK_DIALOG(dialog));
    gtk_widget_destroy(dialog);
    if (answer != GTK_RESPONSE_YES) return;

    std::string firstError;
    for (const auto& path : paths) {
        std::string error;
        if (!DeleteRecursive(path, !permanent, error) && firstError.empty()) firstError = error;
    }
    if (!firstError.empty()) ShowError(firstError);
    ReloadBothPanes();
}

void SearchInPane(int paneIdx) {
    std::string query;
    if (!PromptText("Search", "File name or part of a name:", query)) return;
    GtkTreeModel* model = GTK_TREE_MODEL(g_panes[paneIdx].store);
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter_first(model, &iter)) return;
    do {
        gchar* name = nullptr;
        gtk_tree_model_get(model, &iter, COL_NAME, &name, -1);
        const std::string itemName = name ? name : "";
        g_free(name);
        if (ContainsIgnoreCase(itemName, query)) {
            GtkTreePath* path = gtk_tree_model_get_path(model, &iter);
            GtkTreeSelection* selection =
                gtk_tree_view_get_selection(GTK_TREE_VIEW(g_panes[paneIdx].list));
            gtk_tree_selection_unselect_all(selection);
            gtk_tree_selection_select_path(selection, path);
            gtk_tree_view_set_cursor(GTK_TREE_VIEW(g_panes[paneIdx].list), path, nullptr, FALSE);
            gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(g_panes[paneIdx].list), path, nullptr,
                TRUE, 0.5f, 0.0f);
            gtk_tree_path_free(path);
            return;
        }
    } while (gtk_tree_model_iter_next(model, &iter));
    ShowInfo("No matching item was found in the current folder.", "Search");
}

// ---------------------------------------------------------------------------
// Cây thư mục (nạp lười)
// ---------------------------------------------------------------------------
std::string TreePathOfIter(GtkTreeIter* iter) {
    gchar* path = nullptr;
    gtk_tree_model_get(GTK_TREE_MODEL(g_treeStore), iter, TREE_PATH, &path, -1);
    std::string result = path ? path : "";
    g_free(path);
    return result;
}

void AddTreeChildren(GtkTreeIter* parent, const std::string& dir) {
    GError* error = nullptr;
    GDir* handle = g_dir_open(dir.c_str(), 0, &error);
    if (!handle) {
        if (error) g_error_free(error);
        return;
    }
    std::vector<std::string> children;
    const gchar* name = nullptr;
    while ((name = g_dir_read_name(handle)) != nullptr) {
        if (name[0] == '.') continue;
        const std::string fullPath = EnsureSlash(dir) + name;
        if (IsDirectory(fullPath)) children.emplace_back(name);
    }
    g_dir_close(handle);
    std::sort(children.begin(), children.end(), [](const std::string& a, const std::string& b) {
        return g_ascii_strcasecmp(a.c_str(), b.c_str()) < 0;
    });

    for (const auto& child : children) {
        const std::string fullPath = EnsureSlash(dir) + child;
        GtkTreeIter iter;
        gtk_tree_store_append(g_treeStore, &iter, parent);
        gtk_tree_store_set(g_treeStore, &iter, TREE_LABEL, child.c_str(),
            TREE_PATH, fullPath.c_str(), TREE_LOADED, FALSE, -1);
        // Node con giả để hiện nút mở rộng
        GtkTreeIter dummy;
        gtk_tree_store_append(g_treeStore, &dummy, &iter);
        gtk_tree_store_set(g_treeStore, &dummy, TREE_LABEL, "",
            TREE_PATH, "", TREE_LOADED, FALSE, -1);
    }
}

void InitFolderTree() {
    gtk_tree_store_clear(g_treeStore);

    std::vector<std::pair<std::string, std::string>> roots;
    roots.emplace_back("Filesystem", "/");
    const char* home = g_get_home_dir();
    if (home) roots.emplace_back("Home", home);

    for (const auto& root : roots) {
        GtkTreeIter iter;
        gtk_tree_store_append(g_treeStore, &iter, nullptr);
        gtk_tree_store_set(g_treeStore, &iter, TREE_LABEL, root.first.c_str(),
            TREE_PATH, root.second.c_str(), TREE_LOADED, FALSE, -1);
        GtkTreeIter dummy;
        gtk_tree_store_append(g_treeStore, &dummy, &iter);
        gtk_tree_store_set(g_treeStore, &dummy, TREE_LABEL, "",
            TREE_PATH, "", TREE_LOADED, FALSE, -1);
    }
}

// ---------------------------------------------------------------------------
// Menu chuột phải
// ---------------------------------------------------------------------------
void MenuActionCopy(GtkMenuItem*, gpointer) { CopySelection(g_ctxPane, false); }
void MenuActionCut(GtkMenuItem*, gpointer) { CopySelection(g_ctxPane, true); }
void MenuActionPasteHere(GtkMenuItem*, gpointer) { PasteIntoDirectory(g_panes[g_ctxPane].dir); }
void MenuActionPasteInto(GtkMenuItem*, gpointer) {
    PasteIntoDirectory(IsDirectory(g_ctxPath) ? g_ctxPath : ParentDir(g_ctxPath));
}
void MenuActionRename(GtkMenuItem*, gpointer) { RenameFocused(g_ctxPane); }
void MenuActionDelete(GtkMenuItem*, gpointer) { DeleteSelection(g_ctxPane, false); }
void MenuActionNewFolder(GtkMenuItem*, gpointer) { CreateNewFolder(g_ctxPane); }
void MenuActionNewFile(GtkMenuItem*, gpointer) { CreateNewFile(g_ctxPane); }
void MenuActionOpen(GtkMenuItem*, gpointer) { OpenPath(g_ctxPath); }

std::string MenuContentType(const std::string& path) {
    if (IsDirectory(path)) return "inode/directory";
    gboolean uncertain = FALSE;
    gchar* type = g_content_type_guess(path.c_str(), nullptr, 0, &uncertain);
    std::string result = type ? type : "application/octet-stream";
    g_free(type);
    return result;
}

// Mở tệp bằng ứng dụng người dùng chọn trong menu "Open With".
void MenuActionOpenWith(GtkMenuItem* item, gpointer) {
    const gchar* appId = static_cast<const gchar*>(g_object_get_data(G_OBJECT(item), "xfile-app-id"));
    const gchar* mime = static_cast<const gchar*>(g_object_get_data(G_OBJECT(item), "xfile-mime"));
    if (!appId || !mime) return;

    GAppInfo* chosen = nullptr;
    GList* apps = g_app_info_get_all_for_type(mime);
    for (GList* node = apps; node; node = node->next) {
        if (g_strcmp0(g_app_info_get_id(G_APP_INFO(node->data)), appId) == 0) {
            chosen = G_APP_INFO(node->data);
            break;
        }
    }
    if (chosen) {
        GFile* file = g_file_new_for_path(g_ctxPath.c_str());
        GList* files = g_list_prepend(nullptr, file);
        GError* error = nullptr;
        if (!g_app_info_launch(chosen, files, nullptr, &error)) {
            ShowError(error ? error->message : "Cannot open this file.");
            if (error) g_error_free(error);
        }
        g_list_free(files);
        g_object_unref(file);
    } else {
        ShowError("That application is no longer available.");
    }
    g_list_free_full(apps, g_object_unref);
}

// Thêm mục "Open With" với danh sách ứng dụng cho loại tệp (giống menu mặc định).
void AppendOpenWithMenu(GtkWidget* menu, const std::string& path) {
    const std::string mime = MenuContentType(path);
    GList* apps = g_app_info_get_all_for_type(mime.c_str());
    if (!apps) return;

    GtkWidget* submenu = gtk_menu_new();
    int count = 0;
    for (GList* node = apps; node; node = node->next) {
        GAppInfo* app = G_APP_INFO(node->data);
        const gchar* id = g_app_info_get_id(app);
        const gchar* name = g_app_info_get_display_name(app);
        if (!id || !name || !g_app_info_should_show(app)) continue;
        GtkWidget* entry = gtk_menu_item_new_with_label(name);
        g_object_set_data_full(G_OBJECT(entry), "xfile-app-id", g_strdup(id), g_free);
        g_object_set_data_full(G_OBJECT(entry), "xfile-mime", g_strdup(mime.c_str()), g_free);
        g_signal_connect(entry, "activate", G_CALLBACK(MenuActionOpenWith), nullptr);
        gtk_menu_shell_append(GTK_MENU_SHELL(submenu), entry);
        ++count;
    }
    g_list_free_full(apps, g_object_unref);
    if (count == 0) {
        gtk_widget_destroy(submenu);
        return;
    }

    GtkWidget* title = gtk_menu_item_new_with_label("Open With");
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(title), submenu);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), title);
}

void AppendMenuItem(GtkWidget* menu, const char* label, GCallback callback) {
    GtkWidget* item = gtk_menu_item_new_with_label(label);
    g_signal_connect(item, "activate", callback, nullptr);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
}

void ShowItemMenu(int paneIdx, const std::string& path, GdkEventButton* event) {
    g_ctxPane = paneIdx;
    g_ctxPath = path;
    GtkWidget* menu = gtk_menu_new();
    AppendMenuItem(menu, "Open", G_CALLBACK(MenuActionOpen));
    AppendOpenWithMenu(menu, path);
    AppendMenuItem(menu, "Rename (F2)", G_CALLBACK(MenuActionRename));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    AppendMenuItem(menu, "Copy (Ctrl+C)", G_CALLBACK(MenuActionCopy));
    AppendMenuItem(menu, "Cut (Ctrl+X)", G_CALLBACK(MenuActionCut));
    AppendMenuItem(menu, "Paste into this folder", G_CALLBACK(MenuActionPasteInto));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    AppendMenuItem(menu, "Move to Trash (F8)", G_CALLBACK(MenuActionDelete));
    AppendMenuItem(menu, "New folder (F7)", G_CALLBACK(MenuActionNewFolder));
    AppendMenuItem(menu, "New file", G_CALLBACK(MenuActionNewFile));
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), reinterpret_cast<GdkEvent*>(event));
}

void ShowEmptyAreaMenu(int paneIdx, GdkEventButton* event) {
    g_ctxPane = paneIdx;
    GtkWidget* menu = gtk_menu_new();
    AppendMenuItem(menu, "New file", G_CALLBACK(MenuActionNewFile));
    AppendMenuItem(menu, "New folder (F7)", G_CALLBACK(MenuActionNewFolder));
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    AppendMenuItem(menu, "Paste (Ctrl+V)", G_CALLBACK(MenuActionPasteHere));
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_pointer(GTK_MENU(menu), reinterpret_cast<GdkEvent*>(event));
}

// ---------------------------------------------------------------------------
// Kéo thả: text/uri-list
// ---------------------------------------------------------------------------
GtkTargetEntry g_dragTargets[] = { { const_cast<gchar*>("text/uri-list"), 0, 0 } };

void OnListDragDataGet(GtkWidget*, GdkDragContext*, GtkSelectionData* data, guint, guint,
    gpointer userData) {
    const int paneIdx = GPOINTER_TO_INT(userData);
    g_dragSourcePane = paneIdx;
    const std::vector<std::string> paths = SelectedPaths(paneIdx);
    if (paths.empty()) return;

    std::vector<gchar*> uris;
    for (const auto& path : paths) {
        gchar* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
        if (uri) uris.push_back(uri);
    }
    uris.push_back(nullptr);
    gtk_selection_data_set_uris(data, uris.data());
    for (gchar* uri : uris)
        if (uri) g_free(uri);
}

std::vector<std::string> UrisToPaths(gchar** uris) {
    std::vector<std::string> paths;
    for (int i = 0; uris[i]; ++i) {
        gchar* path = g_filename_from_uri(uris[i], nullptr, nullptr);
        if (path) {
            paths.emplace_back(path);
            g_free(path);
        }
    }
    return paths;
}

void OnListDragDataReceived(GtkWidget*, GdkDragContext* context, gint, gint, GtkSelectionData* data,
    guint, guint, gpointer userData) {
    const int paneIdx = GPOINTER_TO_INT(userData);
    gchar** uris = gtk_selection_data_get_uris(data);
    if (!uris) return;
    const std::vector<std::string> sources = UrisToPaths(uris);
    g_strfreev(uris);
    if (sources.empty()) return;

    const std::string destination = g_dropTargetDir.empty() ? g_panes[paneIdx].dir : g_dropTargetDir;
    // Cùng khung danh sách (cùng thư mục cha): di chuyển; khung khác: sao chép
    if (g_dragSourcePane == paneIdx)
        MoveItemsToFolder(sources, destination);
    else
        CopyItemsToFolder(sources, destination);
    gtk_drag_finish(context, TRUE, FALSE, GDK_CURRENT_TIME);
    ReloadBothPanes();
}

// Ghi nhớ thư mục đích khi kéo lên một hàng thư mục
gboolean OnListDragMotion(GtkWidget* widget, GdkDragContext* context, gint x, gint y, guint time,
    gpointer userData) {
    const int paneIdx = GPOINTER_TO_INT(userData);
    g_dropTargetDir = g_panes[paneIdx].dir;

    GtkTreePath* path = nullptr;
    GtkTreeViewDropPosition position = GTK_TREE_VIEW_DROP_BEFORE;
    if (gtk_tree_view_get_dest_row_at_pos(GTK_TREE_VIEW(widget), x, y, &path, &position) && path) {
        GtkTreeIter iter;
        if (gtk_tree_model_get_iter(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter, path)) {
            gchar* fullPath = nullptr;
            gchar* name = nullptr;
            gboolean isDir = FALSE;
            gtk_tree_model_get(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter,
                COL_PATH, &fullPath, COL_IS_DIR, &isDir, COL_NAME, &name, -1);
            if (isDir && fullPath && name) {
                g_dropTargetDir = std::strcmp(name, "..") == 0 ? ParentDir(g_panes[paneIdx].dir)
                                                               : std::string(fullPath);
            }
            g_free(fullPath);
            g_free(name);
        }
        gtk_tree_path_free(path);
    }
    gdk_drag_status(context, g_dragSourcePane == paneIdx ? GDK_ACTION_MOVE : GDK_ACTION_COPY, time);
    return TRUE;
}

void OnDragEnd(GtkWidget*, GdkDragContext*, gpointer) {
    g_dragSourcePane = -1;
}

void SetupListDragAndDrop(GtkWidget* view, int paneIdx) {
    gtk_drag_source_set(view, GDK_BUTTON1_MASK, g_dragTargets, 1,
        static_cast<GdkDragAction>(GDK_ACTION_COPY | GDK_ACTION_MOVE));
    g_signal_connect(view, "drag-data-get", G_CALLBACK(OnListDragDataGet), GINT_TO_POINTER(paneIdx));
    g_signal_connect(view, "drag-end", G_CALLBACK(OnDragEnd), nullptr);

    gtk_drag_dest_set(view, GTK_DEST_DEFAULT_ALL, g_dragTargets, 1,
        static_cast<GdkDragAction>(GDK_ACTION_COPY | GDK_ACTION_MOVE));
    g_signal_connect(view, "drag-data-received", G_CALLBACK(OnListDragDataReceived),
        GINT_TO_POINTER(paneIdx));
    g_signal_connect(view, "drag-motion", G_CALLBACK(OnListDragMotion), GINT_TO_POINTER(paneIdx));
}

// Cây thư mục: vừa là nguồn kéo vừa là đích thả
void OnTreeDragDataGet(GtkWidget*, GdkDragContext*, GtkSelectionData* data, guint, guint, gpointer) {
    g_dragSourcePane = -1;
    GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(g_tree));
    GtkTreeModel* model = nullptr;
    GList* rows = gtk_tree_selection_get_selected_rows(selection, &model);
    if (!rows) return;

    GtkTreeIter iter;
    std::string path;
    if (gtk_tree_model_get_iter(model, &iter, static_cast<GtkTreePath*>(rows->data)))
        path = TreePathOfIter(&iter);
    g_list_free_full(rows, reinterpret_cast<GDestroyNotify>(gtk_tree_path_free));
    if (path.empty()) return;

    gchar* uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    if (!uri) return;
    gchar* uris[] = { uri, nullptr };
    gtk_selection_data_set_uris(data, uris);
    g_free(uri);
}

// Kéo tệp/thư mục lên một nhánh trong Cây: nhớ thư mục đích và tô sáng hàng đó
gboolean OnTreeDragMotion(GtkWidget* widget, GdkDragContext* context, gint x, gint y, guint time,
    gpointer) {
    GtkTreePath* path = nullptr;
    GtkTreeViewDropPosition position = GTK_TREE_VIEW_DROP_BEFORE;
    std::string dest;
    if (gtk_tree_view_get_dest_row_at_pos(GTK_TREE_VIEW(widget), x, y, &path, &position) && path) {
        GtkTreeIter iter;
        if (gtk_tree_model_get_iter(GTK_TREE_MODEL(g_treeStore), &iter, path))
            dest = TreePathOfIter(&iter);
        if (!dest.empty() && IsDirectory(dest)) {
            gtk_tree_view_set_drag_dest_row(GTK_TREE_VIEW(widget), path, GTK_TREE_VIEW_DROP_INTO_OR_BEFORE);
        } else {
            dest.clear();
            gtk_tree_view_set_drag_dest_row(GTK_TREE_VIEW(widget), nullptr, GTK_TREE_VIEW_DROP_BEFORE);
        }
        gtk_tree_path_free(path);
    } else {
        gtk_tree_view_set_drag_dest_row(GTK_TREE_VIEW(widget), nullptr, GTK_TREE_VIEW_DROP_BEFORE);
    }
    g_treeDropDir = dest;
    gdk_drag_status(context, GDK_ACTION_COPY, time);
    return TRUE;
}

void OnTreeDragLeave(GtkWidget* widget, GdkDragContext*, guint, gpointer) {
    g_treeDropDir.clear();
    gtk_tree_view_set_drag_dest_row(GTK_TREE_VIEW(widget), nullptr, GTK_TREE_VIEW_DROP_BEFORE);
}

void OnTreeDragDataReceived(GtkWidget*, GdkDragContext* context, gint, gint, GtkSelectionData* data,
    guint, guint, gpointer) {
    std::string destination = g_treeDropDir;
    g_treeDropDir.clear();
    gtk_tree_view_set_drag_dest_row(GTK_TREE_VIEW(g_tree), nullptr, GTK_TREE_VIEW_DROP_BEFORE);

    gchar** uris = gtk_selection_data_get_uris(data);
    if (!uris) return;
    const std::vector<std::string> sources = UrisToPaths(uris);
    g_strfreev(uris);

    if (destination.empty()) {
        // Dự phòng: dùng nhánh đang được chọn trong Cây
        GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(g_tree));
        GtkTreeModel* model = nullptr;
        GList* rows = gtk_tree_selection_get_selected_rows(selection, &model);
        if (rows) {
            GtkTreeIter iter;
            if (gtk_tree_model_get_iter(model, &iter, static_cast<GtkTreePath*>(rows->data)))
                destination = TreePathOfIter(&iter);
            g_list_free_full(rows, reinterpret_cast<GDestroyNotify>(gtk_tree_path_free));
        }
    }
    if (destination.empty() || sources.empty()) return;

    // Thả vào Cây: luôn sao chép
    CopyItemsToFolder(sources, destination);
    gtk_drag_finish(context, TRUE, FALSE, GDK_CURRENT_TIME);
    ReloadBothPanes();
}

// ---------------------------------------------------------------------------
// Sự kiện
// ---------------------------------------------------------------------------
gboolean OnListButtonPress(GtkWidget* widget, GdkEventButton* event, gpointer userData) {
    if (event->type != GDK_BUTTON_PRESS || event->button != 3) return FALSE;
    const int paneIdx = GPOINTER_TO_INT(userData);
    g_activePane = paneIdx;
    gtk_widget_grab_focus(g_panes[paneIdx].list);

    GtkTreePath* path = nullptr;
    GtkTreeViewColumn* column = nullptr;
    if (gtk_tree_view_get_path_at_pos(GTK_TREE_VIEW(widget), static_cast<gint>(event->x),
            static_cast<gint>(event->y), &path, &column, nullptr, nullptr) &&
        path) {
        GtkTreeSelection* selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(widget));
        if (!gtk_tree_selection_path_is_selected(selection, path)) {
            gtk_tree_selection_unselect_all(selection);
            gtk_tree_selection_select_path(selection, path);
        }
        GtkTreeIter iter;
        std::string fullPath;
        bool isParent = false;
        if (gtk_tree_model_get_iter(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter, path)) {
            gchar* storedPath = nullptr;
            gchar* name = nullptr;
            gtk_tree_model_get(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter,
                COL_PATH, &storedPath, COL_NAME, &name, -1);
            if (storedPath) fullPath = storedPath;
            isParent = name && std::strcmp(name, "..") == 0;
            g_free(storedPath);
            g_free(name);
        }
        gtk_tree_path_free(path);
        if (isParent) ShowEmptyAreaMenu(paneIdx, event);
        else ShowItemMenu(paneIdx, fullPath, event);
    } else {
        ShowEmptyAreaMenu(paneIdx, event);
    }
    UpdateStatus();
    return TRUE;
}

void OnRowActivated(GtkTreeView*, GtkTreePath* path, GtkTreeViewColumn*, gpointer userData) {
    const int paneIdx = GPOINTER_TO_INT(userData);
    GtkTreeIter iter;
    if (!gtk_tree_model_get_iter(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter, path)) return;

    gchar* fullPath = nullptr;
    gchar* name = nullptr;
    gboolean isDir = FALSE;
    gtk_tree_model_get(GTK_TREE_MODEL(g_panes[paneIdx].store), &iter,
        COL_PATH, &fullPath, COL_NAME, &name, COL_IS_DIR, &isDir, -1);
    if (fullPath && name) {
        g_activePane = paneIdx;
        if (std::strcmp(name, "..") == 0) ReloadPane(paneIdx, ParentDir(g_panes[paneIdx].dir));
        else if (isDir) ReloadPane(paneIdx, fullPath);
        else OpenPath(fullPath);
    }
    g_free(fullPath);
    g_free(name);
}

gboolean OnListFocusIn(GtkWidget*, GdkEventFocus*, gpointer userData) {
    g_activePane = GPOINTER_TO_INT(userData);
    UpdateStatus();
    return FALSE;
}

void OnPathEntryActivate(GtkEntry* entry, gpointer userData) {
    const int paneIdx = GPOINTER_TO_INT(userData);
    g_activePane = paneIdx;
    ReloadPane(paneIdx, gtk_entry_get_text(entry));
}

void OnTreeRowExpanded(GtkTreeView*, GtkTreeIter* iter, GtkTreePath*, gpointer) {
    gboolean loaded = FALSE;
    gtk_tree_model_get(GTK_TREE_MODEL(g_treeStore), iter, TREE_LOADED, &loaded, -1);
    if (loaded) return;
    gtk_tree_store_set(g_treeStore, iter, TREE_LOADED, TRUE, -1);

    GtkTreeIter child;
    while (gtk_tree_model_iter_children(GTK_TREE_MODEL(g_treeStore), &child, iter))
        gtk_tree_store_remove(g_treeStore, &child);

    const std::string dir = TreePathOfIter(iter);
    if (!dir.empty()) AddTreeChildren(iter, dir);
}

void OnTreeSelectionChanged(GtkTreeSelection* selection, gpointer) {
    GtkTreeModel* model = nullptr;
    GtkTreeIter iter;
    if (!gtk_tree_selection_get_selected(selection, &model, &iter)) return;
    const std::string path = TreePathOfIter(&iter);
    if (path.empty()) return;
    ReloadPane(g_activePane, path);
}

gboolean OnWindowKeyPress(GtkWidget*, GdkEventKey* event, gpointer) {
    const guint key = event->keyval;
    const bool ctrl = (event->state & GDK_CONTROL_MASK) != 0;
    const bool shift = (event->state & GDK_SHIFT_MASK) != 0;
    const bool alt = (event->state & GDK_MOD1_MASK) != 0;

    GtkWidget* focus = gtk_window_get_focus(GTK_WINDOW(g_window));
    if (focus && GTK_IS_ENTRY(focus) && !ctrl && !alt) return FALSE;

    if (alt && !ctrl && key == GDK_KEY_Up) {
        ReloadPane(g_activePane, ParentDir(g_panes[g_activePane].dir));
        return TRUE;
    }

    if (ctrl && (key == GDK_KEY_c || key == GDK_KEY_C)) {
        CopySelection(g_activePane, false);
        return TRUE;
    }
    if (ctrl && (key == GDK_KEY_x || key == GDK_KEY_X)) {
        CopySelection(g_activePane, true);
        return TRUE;
    }
    if (ctrl && (key == GDK_KEY_v || key == GDK_KEY_V)) {
        PasteIntoDirectory(g_panes[g_activePane].dir);
        return TRUE;
    }

    switch (key) {
    case GDK_KEY_F1:
        gtk_show_about_dialog(GTK_WINDOW(g_window), "program-name", "xFile", "version",
            "1.0.0 (Linux/GTK3)", "comments",
            "Lightweight dual-pane file manager and viewer.", nullptr);
        return TRUE;
    case GDK_KEY_F2:
        RenameFocused(g_activePane);
        return TRUE;
    case GDK_KEY_F3:
        SearchInPane(g_activePane);
        return TRUE;
    case GDK_KEY_F4: {
        const std::string path = FocusedPath(g_activePane);
        if (!path.empty()) OpenPath(path);
        return TRUE;
    }
    case GDK_KEY_F5:
        CopySelection(g_activePane, false);
        return TRUE;
    case GDK_KEY_F6:
        if (shift) {
            RenameFocused(g_activePane);
        } else {
            MoveItemsToFolder(SelectedPaths(g_activePane), g_panes[1 - g_activePane].dir);
            ReloadBothPanes();
        }
        return TRUE;
    case GDK_KEY_F7:
        CreateNewFolder(g_activePane);
        return TRUE;
    case GDK_KEY_F8:
        DeleteSelection(g_activePane, shift);
        return TRUE;
    case GDK_KEY_F9:
        PasteIntoDirectory(g_panes[g_activePane].dir);
        return TRUE;
    case GDK_KEY_Delete:
        DeleteSelection(g_activePane, shift);
        return TRUE;
    case GDK_KEY_Tab:
        g_activePane = 1 - g_activePane;
        gtk_widget_grab_focus(g_panes[g_activePane].list);
        UpdateStatus();
        return TRUE;
    case GDK_KEY_BackSpace:
        ReloadPane(g_activePane, ParentDir(g_panes[g_activePane].dir));
        return TRUE;
    default:
        break;
    }
    return FALSE;
}

// ---------------------------------------------------------------------------
// Dựng giao diện
// ---------------------------------------------------------------------------
GtkWidget* BuildPane(int paneIdx) {
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    g_panes[paneIdx].pathEntry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_panes[paneIdx].pathEntry),
        paneIdx == 0 ? "Left pane path" : "Right pane path");
    g_signal_connect(g_panes[paneIdx].pathEntry, "activate", G_CALLBACK(OnPathEntryActivate),
        GINT_TO_POINTER(paneIdx));
    gtk_box_pack_start(GTK_BOX(box), g_panes[paneIdx].pathEntry, FALSE, FALSE, 0);

    GtkWidget* scroller = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_AUTOMATIC,
        GTK_POLICY_AUTOMATIC);

    g_panes[paneIdx].store = gtk_list_store_new(COL_COUNT, G_TYPE_STRING,
        G_TYPE_STRING, G_TYPE_STRING, G_TYPE_UINT64, G_TYPE_INT64, G_TYPE_BOOLEAN, G_TYPE_STRING);

    GtkWidget* view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_panes[paneIdx].store));
    gtk_tree_view_set_enable_search(GTK_TREE_VIEW(view), TRUE);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(view)),
        GTK_SELECTION_MULTIPLE);
    g_panes[paneIdx].list = view;

    GtkTreeSortable* sortable = GTK_TREE_SORTABLE(g_panes[paneIdx].store);
    gtk_tree_sortable_set_sort_func(sortable, COL_NAME, SortByName, nullptr, nullptr);
    gtk_tree_sortable_set_sort_func(sortable, COL_SIZE, SortBySize, nullptr, nullptr);
    gtk_tree_sortable_set_sort_func(sortable, COL_MTIME, SortByTime, nullptr, nullptr);
    gtk_tree_sortable_set_sort_column_id(sortable, COL_NAME, GTK_SORT_ASCENDING);

    GtkCellRenderer* nameRenderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn* nameColumn = gtk_tree_view_column_new_with_attributes("Name", nameRenderer,
        "text", COL_NAME, nullptr);
    gtk_tree_view_column_set_sort_column_id(nameColumn, COL_NAME);
    gtk_tree_view_column_set_expand(nameColumn, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), nameColumn);

    GtkCellRenderer* sizeRenderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn* sizeColumn = gtk_tree_view_column_new_with_attributes("Size", sizeRenderer,
        "text", COL_SIZE_TEXT, nullptr);
    gtk_tree_view_column_set_sort_column_id(sizeColumn, COL_SIZE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), sizeColumn);

    GtkCellRenderer* dateRenderer = gtk_cell_renderer_text_new();
    GtkTreeViewColumn* dateColumn = gtk_tree_view_column_new_with_attributes("Modified", dateRenderer,
        "text", COL_DATE_TEXT, nullptr);
    gtk_tree_view_column_set_sort_column_id(dateColumn, COL_MTIME);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), dateColumn);

    gtk_container_add(GTK_CONTAINER(scroller), view);
    gtk_box_pack_start(GTK_BOX(box), scroller, TRUE, TRUE, 0);

    g_signal_connect(view, "row-activated", G_CALLBACK(OnRowActivated), GINT_TO_POINTER(paneIdx));
    g_signal_connect(view, "button-press-event", G_CALLBACK(OnListButtonPress),
        GINT_TO_POINTER(paneIdx));
    g_signal_connect(view, "focus-in-event", G_CALLBACK(OnListFocusIn), GINT_TO_POINTER(paneIdx));

    SetupListDragAndDrop(view, paneIdx);
    return box;
}

void OnToolbarUp(GtkButton*, gpointer) { ReloadPane(g_activePane, ParentDir(g_panes[g_activePane].dir)); }
void OnToolbarRefresh(GtkButton*, gpointer) { ReloadPane(g_activePane, g_panes[g_activePane].dir); }
void OnToolbarNewFolder(GtkButton*, gpointer) { CreateNewFolder(g_activePane); }
void OnToolbarNewFile(GtkButton*, gpointer) { CreateNewFile(g_activePane); }
void OnToolbarDelete(GtkButton*, gpointer) { DeleteSelection(g_activePane, false); }

void BuildToolbar(GtkWidget* box) {
    GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_container_set_border_width(GTK_CONTAINER(bar), 4);

    struct ButtonSpec {
        const char* label;
        GCallback callback;
    };
    const ButtonSpec buttons[] = {
        { "Up", G_CALLBACK(OnToolbarUp) },
        { "Refresh", G_CALLBACK(OnToolbarRefresh) },
        { "New folder (F7)", G_CALLBACK(OnToolbarNewFolder) },
        { "New file", G_CALLBACK(OnToolbarNewFile) },
        { "Delete (F8)", G_CALLBACK(OnToolbarDelete) },
    };
    for (const auto& spec : buttons) {
        GtkWidget* button = gtk_button_new_with_label(spec.label);
        g_signal_connect(button, "clicked", spec.callback, nullptr);
        gtk_box_pack_start(GTK_BOX(bar), button, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(box), bar, FALSE, FALSE, 0);
}

}  // namespace

int main(int argc, char** argv) {
    gtk_init(&argc, &argv);

    g_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_window), "xFile - Lightweight file manager and viewer");
    gtk_window_set_default_size(GTK_WINDOW(g_window), 1280, 760);
    g_signal_connect(g_window, "destroy", G_CALLBACK(gtk_main_quit), nullptr);
    g_signal_connect(g_window, "key-press-event", G_CALLBACK(OnWindowKeyPress), nullptr);

    GtkWidget* rootBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(g_window), rootBox);

    BuildToolbar(rootBox);

    GtkWidget* outerPaned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_box_pack_start(GTK_BOX(rootBox), outerPaned, TRUE, TRUE, 0);

    GtkWidget* treeScroller = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_widget_set_size_request(treeScroller, 230, -1);
    g_treeStore = gtk_tree_store_new(TREE_COUNT, G_TYPE_STRING, G_TYPE_STRING,
        G_TYPE_BOOLEAN);
    g_tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(g_treeStore));
    GtkCellRenderer* treeRenderer = gtk_cell_renderer_text_new();
    gtk_tree_view_append_column(GTK_TREE_VIEW(g_tree),
        gtk_tree_view_column_new_with_attributes("Folders", treeRenderer, "text", TREE_LABEL,
            nullptr));
    gtk_container_add(GTK_CONTAINER(treeScroller), g_tree);
    gtk_paned_pack1(GTK_PANED(outerPaned), treeScroller, FALSE, FALSE);

    gtk_drag_source_set(g_tree, GDK_BUTTON1_MASK, g_dragTargets, 1,
        static_cast<GdkDragAction>(GDK_ACTION_COPY | GDK_ACTION_MOVE));
    g_signal_connect(g_tree, "drag-data-get", G_CALLBACK(OnTreeDragDataGet), nullptr);
    gtk_drag_dest_set(g_tree, GTK_DEST_DEFAULT_ALL, g_dragTargets, 1,
        static_cast<GdkDragAction>(GDK_ACTION_COPY | GDK_ACTION_MOVE));
    g_signal_connect(g_tree, "drag-data-received", G_CALLBACK(OnTreeDragDataReceived), nullptr);
    g_signal_connect(g_tree, "drag-motion", G_CALLBACK(OnTreeDragMotion), nullptr);
    g_signal_connect(g_tree, "drag-leave", G_CALLBACK(OnTreeDragLeave), nullptr);
    g_signal_connect(g_tree, "drag-end", G_CALLBACK(OnDragEnd), nullptr);
    g_signal_connect(g_tree, "row-expanded", G_CALLBACK(OnTreeRowExpanded), nullptr);
    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(g_tree)), "changed",
        G_CALLBACK(OnTreeSelectionChanged), nullptr);

    GtkWidget* panesPaned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_paned_pack1(GTK_PANED(panesPaned), BuildPane(0), TRUE, FALSE);
    gtk_paned_pack2(GTK_PANED(panesPaned), BuildPane(1), TRUE, FALSE);
    gtk_paned_pack2(GTK_PANED(outerPaned), panesPaned, TRUE, FALSE);

    g_status = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(g_status), 0.0f);
    gtk_widget_set_margin_start(g_status, 6);
    gtk_widget_set_margin_end(g_status, 6);
    gtk_widget_set_margin_top(g_status, 3);
    gtk_widget_set_margin_bottom(g_status, 3);
    gtk_box_pack_start(GTK_BOX(rootBox), g_status, FALSE, FALSE, 0);

    InitFolderTree();

    const char* startDir = g_get_home_dir();
    if (!startDir || !IsDirectory(startDir)) startDir = "/";
    ReloadPane(0, startDir);
    ReloadPane(1, startDir);
    g_activePane = 0;
    gtk_widget_grab_focus(g_panes[0].list);
    UpdateStatus();

    gtk_widget_show_all(g_window);
    gtk_main();
    return 0;
}
