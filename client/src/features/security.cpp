#include "features/security.hpp"

#include "app/gui.h"
#include "core/log.hpp"
#include "sdk/gmod_lua.hpp"

namespace sinewave::features {
namespace {

struct AntiScreengrabImpl {
    int applied_state = -1; // -1 unknown, 0 off, 1 on
    bool logged = false;

    void apply(bool enabled) {
        const int wanted = enabled ? 1 : 0;
        if (wanted == applied_state) {
            return;
        }
        std::string script;
        if (enabled) {
            script =
                "if not _G.__sw_cap_hook then "
                "_G.__sw_cap_hook=true "
                "local orig=render.Capture "
                "render.Capture=function(data) "
                "if not _G.__sw_bypass then return orig(data) end "
                "local was_on=_G.__sw_chams_on "
                "local was_hands=_G.__sw_chams_hands "
                "_G.__sw_chams_on=false "
                "_G.__sw_chams_hands=false "
                "local res=orig(data) "
                "_G.__sw_chams_on=was_on "
                "_G.__sw_chams_hands=was_hands "
                "return res "
                "end "
                "end "
                "_G.__sw_bypass=true";
        } else {
            script = "_G.__sw_bypass=false";
        }
        if (sdk::GmodLua::instance().exec(script)) {
            applied_state = wanted;
        } else if (!logged) {
            logged = true;
            log::warn("anti-screengrab: failed to install Lua capture hook (will retry)");
        }
    }

    void on_create_move() {
        apply(gui::features().misc.screengrab_bypass);
    }

    void reset() {
        if (applied_state == 1) {
            apply(false);
        }
        applied_state = -1;
    }
};

AntiScreengrabImpl& impl() {
    static AntiScreengrabImpl value;
    return value;
}

} // namespace

AntiScreengrab& AntiScreengrab::instance() {
    static AntiScreengrab instance;
    return instance;
}

void AntiScreengrab::on_create_move() {
    impl().on_create_move();
}

void AntiScreengrab::reset() {
    impl().reset();
}

} // namespace sinewave::features
