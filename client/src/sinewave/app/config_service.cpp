
// ================================================================================
// Source published by: @imguisource_bot
// Follow: t.me/ImGui_Source_FIXNEY (ImGui Source)
// Backup: t.me/il2cpp_src (shit src 🧨)
// ================================================================================

#include "app/config_service.h"
#include "helpers/text_field.h"

#include <cstring>

namespace config_service
{
    namespace
    {
        std::vector<std::string> list = { "main", "legit" };

        bool taken(const std::string& name, int except)
        {
            for (int i = 0; i < (int)list.size(); ++i)
                if (i != except && !_stricmp(list[i].c_str(), name.c_str()))
                    return true;
            return false;
        }

        std::string free_name(const std::string& name, int except = -1)
        {
            std::string candidate = name;
            for (int n = 2; taken(candidate, except); ++n)
                candidate = name + " " + std::to_string(n);
            return candidate;
        }

        void add(const std::string& name, configs_page::state& page)
        {
            list.insert(list.begin(), name);
            if (page.loaded >= 0)
                ++page.loaded;
        }

        std::string rename(configs_page::state& page)
        {
            const int    i     = page.renamed;
            const size_t first = page.new_name.find_first_not_of(' ');
            page.renamed = -1;
            if (first == std::string::npos)
                return {};
            const std::string want = page.new_name.substr(first, page.new_name.find_last_not_of(' ') - first + 1);
            if (want == list[i])
                return {};
            list[i] = free_name(want, i);
            return "Renamed to " + list[i];
        }
    }

    const std::vector<std::string>& names() { return list; }

    std::string run(configs_page::action a, configs_page::state& page)
    {
        using configs_page::action;
        const int i = page.target;
        const std::string renamed = page.renamed >= 0 ? rename(page) : "";
        switch (a)
        {
        case action::create:
            add(free_name("config"), page);
            page.loaded   = 0;
            page.renaming = 0;
            page.new_name.clear();
            text_field::focus("rename");
            return {};
        case action::load:
            page.loaded = i;
            return list[i] + " loaded";
        case action::save:
            return list[i] + " saved";
        case action::duplicate:
        {
            const std::string name = free_name(list[i]);
            add(name, page);
            return name + " created";
        }
        case action::remove:
        {
            const std::string name = list[i];
            list.erase(list.begin() + i);
            if (page.loaded == i)     page.loaded = -1;
            else if (page.loaded > i) --page.loaded;
            return name + " deleted";
        }
        default:
            return renamed;
        }
    }
}
