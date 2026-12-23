
// ================================================================================
// Origin: @imguisource_bot
// Community:
//  - ImGui Source: @ImGui_Source_FIXNEY
//  - shit src 🧨: @il2cpp_src
// ================================================================================

#include "pages/configs_page.h"
#include "helpers/draw.h"
#include "helpers/fonts.h"
#include "helpers/row_menu.h"
#include "helpers/text_field.h"
#include "helpers/widgets.h"
#include "theme/anim.h"
#include "theme/colors.h"
#include "theme/layout.h"

#include "imgui_internal.h"

namespace configs_page
{
    namespace
    {
        using icons::icon;

        constexpr const char* more_items[] = { "Rename", "Duplicate", "Delete" };
        enum { more_rename, more_duplicate, more_remove };

        action draw_toolbar(rect bar, state& s)
        {
            action a = action::none;
            widgets::switch_button("Auto-Save", &s.auto_save, bar.cut_right(132.f, layout::toolbar_gap));
            widgets::hint("Saves every change");
            if (widgets::icon_button("folder", bar.cut_right(bar.height(), layout::toolbar_gap), icon::configs, 18, true))
                a = action::open_folder;
            widgets::hint("Open the configs folder");
            if (widgets::button("Create Config", bar))
                a = action::create;
            return a;
        }

        void start_rename(state& s, int index, const std::string& name)
        {
            s.renaming = index;
            s.new_name = name;
            text_field::focus("rename");
        }

        void draw_rename(const rect& field, state& s, const std::string& name)
        {
            // esc keeps the old name
            const bool entered = text_field::draw("rename", s.new_name, field, name.c_str());
            if (!entered && text_field::is_focused("rename"))
                return;
            text_field::unfocus();
            if (!ImGui::IsKeyPressed(ImGuiKey_Escape, false))
                s.renamed = s.renaming;
            s.renaming = -1;
        }

        action draw_row(const rect& row, int index, state& s, const std::string& name)
        {
            action      a  = action::none;
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float on = anim::follow("loaded", s.loaded == index ? 1.f : 0.f, 16.f);
            dl->AddRectFilled(row.min, row.max, widgets::faded(colors::mix(colors::card, colors::fill_hot, on)), layout::card_radius);
            dl->AddRect(row.min, row.max, widgets::faded(colors::mix(colors::line, colors::edge, on)), layout::card_radius);

            rect         line = row.inset(10.f, 0.f);
            const ImVec2 size(layout::row_button, layout::row_button);
            const rect   more = line.cut_right(size.x, 4.f).align_center(size);
            if (widgets::icon_button("save", line.cut_right(size.x, 4.f).align_center(size), icon::save, 16))
                a = action::save;
            widgets::hint("Save");
            if (widgets::icon_button("load", line.cut_right(size.x, 10.f).align_center(size), icon::load, 16))
                a = action::load;
            widgets::hint("Load");

            const ImGuiID menu = ImGui::GetID("menu");
            if (widgets::dots_button("more", more, row_menu::is_open_for(menu)))
                row_menu::open(menu, more, more_items, IM_ARRAYSIZE(more_items));
            widgets::hint("More");
            switch (row_menu::take(menu))
            {
            case more_rename:    start_rename(s, index, name); break;
            case more_duplicate: a = action::duplicate;        break;
            case more_remove:    a = action::remove;           break;
            }
            if (s.renaming == index)
            {
                draw_rename(line.align_left(ImVec2(ImMin(line.width(), 260.f), layout::field_h)), s, name);
                return a;
            }
            line.min.x += 6.f;
            draw::text_fit(dl, fonts::body(), line, widgets::faded(colors::mix(colors::text_soft, colors::text, on)), name.c_str());
            return a;
        }
    }

    action render(const rect& content, state& s, const std::vector<std::string>& names)
    {
        ImDrawList* dl   = ImGui::GetWindowDrawList();
        rect        area = content;
        action      a    = draw_toolbar(area.cut_top(layout::field_h, layout::gap), s);

        widgets::page p    = widgets::begin_page("configs", area);
        rect          list = rect(p.left.area.min, p.right.area.max);
        for (int i = 0; i < (int)names.size(); ++i)
        {
            const rect       row   = list.cut_top(layout::config_row_h, layout::config_gap);
            const draw::mark start = draw::begin(dl);
            ImGui::PushID(names[i].c_str());
            if (const action clicked = draw_row(row, i, s, names[i]); clicked != action::none)
            {
                a        = clicked;
                s.target = i;
            }
            ImGui::PopID();
            widgets::build_up(start, row, (float)ImMin(i, 8) * 0.7f);
        }
        p.left.end = names.empty() ? p.top : list.min.y - layout::config_gap;
        if (names.empty())
            draw::text(dl, fonts::body(), area, widgets::faded(colors::text_muted), "No configs yet", 0.5f);
        widgets::end_page(p);
        return a;
    }
}
