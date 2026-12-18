/*
 * Dynamic user icon registry for CherryTree.
 * Released under the same GPL-3.0-or-later terms as CherryTree.
 */
#pragma once

#include <charconv>
#include <map>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>
#include <utility>

class CtUserIconRegistry
{
public:
    // CtTreeStore stores customIconId in a guint16. Do not use values above 65535.
    static constexpr int first_id = 32768;
    static constexpr int last_id = 65535;

    static bool is_svg_filename(const std::string& name)
    {
        if (name.size() <= 4 || name.find_first_of("/\\\r\n\t") != std::string::npos ||
            name.find('\0') != std::string::npos) {
            return false;
        }
        const auto n = name.size();
        return name[n-4] == '.' &&
            (name[n-3] == 's' || name[n-3] == 'S') &&
            (name[n-2] == 'v' || name[n-2] == 'V') &&
            (name[n-1] == 'g' || name[n-1] == 'G');
    }

    // Parse into a temporary map; a damaged registry must never silently reassign IDs.
    bool deserialize(const std::string& data)
    {
        CtUserIconRegistry candidate;
        std::istringstream in(data);
        std::string line;
        if (!std::getline(in, line) || line != "cherrytree-user-icons-v1") return false;
        while (std::getline(in, line)) {
            const auto tab = line.find('\t');
            if (tab == std::string::npos) return false;
            int id = 0;
            const auto result = std::from_chars(line.data(), line.data() + tab, id);
            if (result.ec != std::errc{} || result.ptr != line.data() + tab ||
                id < first_id || id > last_id) return false;
            const auto name = line.substr(tab+1);
            if (!is_svg_filename(name) || candidate._filenames.count(id) ||
                candidate._ids.count(name)) return false;
            candidate._filenames.emplace(id, name);
            candidate._ids.emplace(name, id);
        }
        *this = std::move(candidate);
        return true;
    }

    std::string serialize() const
    {
        std::string result = "cherrytree-user-icons-v1\n";
        for (const auto& entry : _filenames)
            result += std::to_string(entry.first) + '\t' + entry.second + '\n';
        return result;
    }

    // Assign monotonically, retain tombstones, and never recycle a removed filename's ID.
    int register_filename(const std::string& name)
    {
        if (!is_svg_filename(name)) return 0;
        const auto found = _ids.find(name);
        if (found != _ids.end()) return found->second;
        const int id = _filenames.empty() ? first_id : _filenames.rbegin()->first + 1;
        if (id > last_id) return 0;
        _filenames.emplace(id, name);
        _ids.emplace(name, id);
        return id;
    }

    bool contains(int id) const { return _filenames.count(id) != 0; }

    static std::string theme_name(int id)
    {
        // Generated names avoid collisions with stock icon names or identical file stems.
        return "ct-user-svg-" + std::to_string(id);
    }

    void mark_available(int id)
    {
        if (contains(id)) _available.emplace(id, theme_name(id));
    }

    const char* available_icon(int id) const
    {
        const auto it = _available.find(id);
        return it == _available.end() ? nullptr : it->second.c_str();
    }

    std::vector<int> available_ids() const
    {
        std::vector<int> result;
        for (const auto& entry : _available) result.push_back(entry.first);
        return result;
    }

private:
    std::map<int, std::string> _filenames;
    std::map<std::string, int> _ids;
    std::map<int, std::string> _available;
};

// Scan once at startup. Returns the generated GTK icon cache path on success.
std::string ct_load_user_icons(const std::string& directory, CtUserIconRegistry& registry);
