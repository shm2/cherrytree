/*
 * Dynamic user icon discovery for CherryTree.
 * Released under the same GPL-3.0-or-later terms as CherryTree.
 */
#include "ct_user_icons.h"
#include <algorithm>
#include <glib.h>
#include <glib/gstdio.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <spdlog/spdlog.h>

namespace {
std::string join_path(const std::string& directory, const std::string& leaf)
{
    gchar* path = g_build_filename(directory.c_str(), leaf.c_str(), nullptr);
    std::string result(path);
    g_free(path);
    return result;
}

struct RegistryLock {
    std::string path;
    bool acquired = false;

    explicit RegistryLock(std::string dirname) : path(std::move(dirname))
    {
        // The lock directory serializes concurrent CherryTree startups.
        for (int attempt = 0; attempt < 40; ++attempt) {
            if (g_mkdir(path.c_str(), 0700) == 0) {
                acquired = true;
                return;
            }
            g_usleep(50000);
        }
    }
    ~RegistryLock() { if (acquired) g_rmdir(path.c_str()); }
    RegistryLock(const RegistryLock&) = delete;
    RegistryLock& operator=(const RegistryLock&) = delete;
};

bool read_file(const std::string& path, std::string& content)
{
    gchar* bytes = nullptr;
    gsize length = 0;
    GError* error = nullptr;
    if (!g_file_get_contents(path.c_str(), &bytes, &length, &error)) {
        if (error) {
            spdlog::warn("Custom icons: cannot read {}: {}", path, error->message);
            g_error_free(error);
        }
        return false;
    }
    content.assign(bytes, length);
    g_free(bytes);
    return true;
}

bool write_file(const std::string& path, const std::string& content)
{
    GError* error = nullptr;
    if (!g_file_set_contents(path.c_str(), content.data(), static_cast<gssize>(content.size()), &error)) {
        if (error) {
            spdlog::warn("Custom icons: cannot write {}: {}", path, error->message);
            g_error_free(error);
        }
        return false;
    }
    return true;
}

bool is_valid_svg(const std::string& path)
{
    // Bound startup work and reject symlinks or invalid/non-SVG image data.
    GStatBuf stat_info{};
    if (g_file_test(path.c_str(), G_FILE_TEST_IS_SYMLINK) ||
        !g_file_test(path.c_str(), G_FILE_TEST_IS_REGULAR) ||
        g_stat(path.c_str(), &stat_info) != 0 || stat_info.st_size <= 0 ||
        stat_info.st_size > 8 * 1024 * 1024) return false;

    auto* format = gdk_pixbuf_get_file_info(path.c_str(), nullptr, nullptr);
    if (!format) return false;
    gchar* format_name = gdk_pixbuf_format_get_name(format);
    const bool svg = format_name && g_strcmp0(format_name, "svg") == 0;
    g_free(format_name);
    if (!svg) return false;

    GError* error = nullptr;
    auto* pixbuf = gdk_pixbuf_new_from_file_at_scale(path.c_str(), 24, 24, TRUE, &error);
    const bool valid = pixbuf != nullptr;
    if (pixbuf) g_object_unref(pixbuf);
    if (error) g_error_free(error);
    return valid;
}
} // namespace

std::string ct_load_user_icons(const std::string& directory, CtUserIconRegistry& registry)
{
    if (g_mkdir_with_parents(directory.c_str(), 0700) != 0) {
        spdlog::warn("Custom icons: cannot create {}", directory);
        return {};
    }
    RegistryLock lock(join_path(directory, ".registry-lock"));
    if (!lock.acquired) {
        spdlog::warn("Custom icons: registry locked in {}; close other instances before clearing a stale lock", directory);
        return {};
    }
    const auto registry_path = join_path(directory, "icon-registry.tsv");
    const auto cache_path = join_path(directory, ".ct-icon-cache");
    if (g_mkdir_with_parents(cache_path.c_str(), 0700) != 0) {
        spdlog::warn("Custom icons: cannot create {}", cache_path);
        return {};
    }

    CtUserIconRegistry candidate;
    std::string old_data;
    if (g_file_test(registry_path.c_str(), G_FILE_TEST_EXISTS)) {
        if (!read_file(registry_path, old_data) || !candidate.deserialize(old_data)) {
            spdlog::warn("Custom icons: invalid registry {}; refusing to reassign IDs", registry_path);
            return {};
        }
    }

    GError* error = nullptr;
    GDir* dir = g_dir_open(directory.c_str(), 0, &error);
    if (!dir) {
        if (error) {
            spdlog::warn("Custom icons: cannot scan {}: {}", directory, error->message);
            g_error_free(error);
        }
        return {};
    }
    std::vector<std::string> filenames;
    while (const gchar* entry = g_dir_read_name(dir)) {
        if (CtUserIconRegistry::is_svg_filename(entry)) filenames.emplace_back(entry);
    }
    g_dir_close(dir);
    std::sort(filenames.begin(), filenames.end());

    for (const auto& filename : filenames) {
        const auto source = join_path(directory, filename);
        if (!is_valid_svg(source)) {
            spdlog::warn("Custom icons: skipping invalid or oversized SVG {}", source);
            continue;
        }
        const int id = candidate.register_filename(filename);
        if (!id) {
            spdlog::warn("Custom icons: no free ID for {}", filename);
            continue;
        }
        const auto destination = join_path(cache_path, CtUserIconRegistry::theme_name(id) + ".svg");
        std::string content;
        if (read_file(source, content) && write_file(destination, content)) {
            candidate.mark_available(id);
        }
    }

    // GLib replaces files using a temporary file + rename. Never expose new IDs
    // unless the assignment registry was saved successfully.
    const auto new_data = candidate.serialize();
    if (new_data != old_data && !write_file(registry_path, new_data)) return {};
    registry = std::move(candidate);
    spdlog::info("Custom icons: loaded {} SVGs from {}", registry.available_ids().size(), directory);
    return cache_path;
}
