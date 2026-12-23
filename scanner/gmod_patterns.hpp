#pragma once
// Garry's Mod x64 pattern catalog — build 2026-12-14
// Every pattern has exactly one match in its module at the time of writing.
// For kind=slot, resolve target_rva and dereference the pointer at module_base+target_rva.
// For kind=object, module_base+target_rva is the object address itself.

namespace sinewave::patterns {
    inline constexpr const char* cclienteffectregistration_s_phead_module = "client.dll";
    inline constexpr const char* cclienteffectregistration_s_phead = "48 8B 1D ?? ?? ?? ?? 48 85 DB 74 ?? 0F 1F 40 ?? 48 8B 0B";
    inline constexpr const char* cclienteffectregistration_s_phead_rva = "0x39bd10";
    inline constexpr const char* cclienteffectregistration_s_phead_target_rva = "0xa5a288";

    inline constexpr const char* checkforsequencechange_module = "client.dll";
    inline constexpr const char* checkforsequencechange = "48 85 D2 0F 84 ?? ?? ?? ?? 48 89 6C 24 ?? 48 89 74 24 ?? 48 89 7C 24";
    inline constexpr const char* checkforsequencechange_rva = "0x2d6340";

    inline constexpr const char* cl_move_module = "engine.dll";
    inline constexpr const char* cl_move = "48 89 5C 24 20 55 48 8D AC 24 ?? ?? ?? ?? B8 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 2B E0 83 3D ?? ?? ?? ?? 02 0F B6 DA 0F 29 B4 24";
    inline constexpr const char* cl_move_rva = "0x9c1d0";

    inline constexpr const char* predictionrandomseed_module = "client.dll";
    inline constexpr const char* predictionrandomseed = "0F B6 1D ?? ?? ?? ?? 0F 29 74 24";
    inline constexpr const char* predictionrandomseed_rva = "0x368c55";
    inline constexpr const char* predictionrandomseed_target_rva = "0x87d080";

    inline constexpr const char* predictionplayer_module = "client.dll";
    inline constexpr const char* predictionplayer = "44 89 15 ?? ?? ?? ?? 66 0F 6E 87";
    inline constexpr const char* predictionplayer_rva = "0x2b95b1";
    inline constexpr const char* predictionplayer_target_rva = "0x87d0e8";

    inline constexpr const char* imovehelper_module = "client.dll";
    inline constexpr const char* imovehelper = "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 48 8B 03 48 8B CB FF 90 ?? ?? ?? ?? 48 8B 4B";
    inline constexpr const char* imovehelper_rva = "0x253e7f";
    inline constexpr const char* imovehelper_target_rva = "0xa302c8";

    inline constexpr const char* cclientstate_module = "engine.dll";
    inline constexpr const char* cclientstate = "48 8D 0D ?? ?? ?? ?? C6 05 ?? ?? ?? ?? ?? E8 ?? ?? ?? ?? E8";
    inline constexpr const char* cclientstate_rva = "0x1cc664";
    inline constexpr const char* cclientstate_target_rva = "0x656200";

    inline constexpr const char* isurface_startdrawing_module = "vguimatsurface.dll";
    inline constexpr const char* isurface_startdrawing = "40 53 56 57 48 83 EC ?? 48 8B F9 80";
    inline constexpr const char* isurface_startdrawing_rva = "0x1c110";

    inline constexpr const char* isurface_finishdrawing_module = "vguimatsurface.dll";
    inline constexpr const char* isurface_finishdrawing = "40 53 48 83 EC 20 33 C9 E8 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 10 03 00 00";
    inline constexpr const char* isurface_finishdrawing_rva = "0x17130";

    inline constexpr const char* predictioncopy_transferdata_module = "client.dll";
    inline constexpr const char* predictioncopy_transferdata = "48 89 5C 24 ?? 48 89 6C 24 ?? 48 89 74 24 ?? 57 48 83 EC ?? FF 05";
    inline constexpr const char* predictioncopy_transferdata_rva = "0x2bc7a0";

    inline constexpr const char* getinterpolationtime_module = "engine.dll";
    inline constexpr const char* getinterpolationtime = "48 83 EC ?? 48 8B 05 ?? ?? ?? ?? 48 85 C0 75 ?? 48 8B 0D ?? ?? ?? ?? 48 8D 15";
    inline constexpr const char* getinterpolationtime_rva = "0xb1740";

    inline constexpr const char* cl_runprediction_module = "engine.dll";
    inline constexpr const char* cl_runprediction = "48 83 EC ?? 83 3D ?? ?? ?? ?? ?? 75 ?? 83 3D";
    inline constexpr const char* cl_runprediction_rva = "0xa1220";

    inline constexpr const char* studio_getbonecache_module = "client.dll";
    inline constexpr const char* studio_getbonecache = "48 89 5C 24 ?? 57 48 83 EC ?? 48 8B F9 FF 15 ?? ?? ?? ?? 8B D8 48 8B 05 ?? ?? ?? ?? 48 3B D8 74 ?? 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? 84 C0 75 ?? F3 90 45 33 C0 48 8D 0D ?? ?? ?? ?? 8B D3 FF 15 ?? ?? ?? ?? EB ?? 90 8B 05 ?? ?? ?? ?? FF C0 89 05 ?? ?? ?? ?? 48 8B D7 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 8B 15";
    inline constexpr const char* studio_getbonecache_rva = "0x191260";

    inline constexpr const char* clc_move_vtable_module = "engine.dll";
    inline constexpr const char* clc_move_vtable = "48 8D 05 ?? ?? ?? ?? 48 C7 44 24 70 00 00 00 00 48 89 44 24 60 E8 ?? ?? ?? ?? 48 8D 4D B0 E8";
    inline constexpr const char* clc_move_vtable_rva = "0x9c353";
    inline constexpr const char* clc_move_vtable_target_rva = "0x3a2b68";

    inline constexpr const char* cinput_global_module = "client.dll";
    inline constexpr const char* cinput_global = "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 85 C0 0F 85 ?? ?? ?? ?? E8 ?? ?? ?? ??";
    inline constexpr const char* cinput_global_rva = "0x72a0c";
    inline constexpr const char* cinput_global_target_rva = "0x896b90";
    inline constexpr const char* cinput_global_kind = "slot";

    inline constexpr const char* clientmode_global_module = "client.dll";
    inline constexpr const char* clientmode_global = "48 8B 0D ?? ?? ?? ?? 48 8B D3 48 8B 01 FF 50 ?? 84 C0 74 ?? 0F B6 83 ?? ?? ?? ??";
    inline constexpr const char* clientmode_global_rva = "0x1c5eb5";
    inline constexpr const char* clientmode_global_target_rva = "0xa47c88";
    inline constexpr const char* clientmode_global_kind = "slot";

    inline constexpr const char* globalvars_global_module = "client.dll";
    inline constexpr const char* globalvars_global = "48 8B 05 ?? ?? ?? ?? 44 8B 40 ??";
    inline constexpr const char* globalvars_global_rva = "0x64d47";
    inline constexpr const char* globalvars_global_target_rva = "0x8818f8";
    inline constexpr const char* globalvars_global_kind = "slot";

    inline constexpr const char* viewrender_global_module = "client.dll";
    inline constexpr const char* viewrender_global = "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B 03 48 8D 54 24 ??";
    inline constexpr const char* viewrender_global_rva = "0x1770b8";
    inline constexpr const char* viewrender_global_target_rva = "0xa38078";
    inline constexpr const char* viewrender_global_kind = "slot";

    inline constexpr const char* entitylist_global_module = "client.dll";
    inline constexpr const char* entitylist_global = "48 8B 0D ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ??";
    inline constexpr const char* entitylist_global_rva = "0x54684";
    inline constexpr const char* entitylist_global_target_rva = "0x881f70";
    inline constexpr const char* entitylist_global_kind = "slot";

    inline constexpr const char* prediction_global_module = "client.dll";
    inline constexpr const char* prediction_global = "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? 84 C0 74 ?? B2 01";
    inline constexpr const char* prediction_global_rva = "0xd9ac5";
    inline constexpr const char* prediction_global_target_rva = "0x8680c8";
    inline constexpr const char* prediction_global_kind = "slot";

    inline constexpr const char* gamemovement_global_module = "client.dll";
    inline constexpr const char* gamemovement_global = "48 8B 0D ?? ?? ?? ?? 48 8B D7 4C 8B 05 ?? ?? ?? ??";
    inline constexpr const char* gamemovement_global_rva = "0x2b986d";
    inline constexpr const char* gamemovement_global_target_rva = "0x896b88";
    inline constexpr const char* gamemovement_global_kind = "slot";

    inline constexpr const char* chlclient_instance_module = "client.dll";
    inline constexpr const char* chlclient_instance = "48 8D 0D ?? ?? ?? ?? E9 ?? ?? ?? ?? CC 40 55";
    inline constexpr const char* chlclient_instance_rva = "0x208e13";
    inline constexpr const char* chlclient_instance_target_rva = "0x881dc0";
    inline constexpr const char* chlclient_instance_kind = "object";

    inline constexpr const char* engineclient_global_module = "engine.dll";
    inline constexpr const char* engineclient_global = "48 8B 0D ?? ?? ?? ?? 48 85 C9 75 ?? B0 01";
    inline constexpr const char* engineclient_global_rva = "0x1f540";
    inline constexpr const char* engineclient_global_target_rva = "0x49d3b8";
    inline constexpr const char* engineclient_global_kind = "slot";

    inline constexpr const char* modelrender_global_module = "engine.dll";
    inline constexpr const char* modelrender_global = "48 8B 0D ?? ?? ?? ?? 48 8B 11 FF 52 ?? 48 83 3D ?? ?? ?? ?? 00";
    inline constexpr const char* modelrender_global_rva = "0x113a42";
    inline constexpr const char* modelrender_global_target_rva = "0x4d8078";
    inline constexpr const char* modelrender_global_kind = "slot";

    inline constexpr const char* modelinfo_global_module = "engine.dll";
    inline constexpr const char* modelinfo_global = "48 8B 0D ?? ?? ?? ?? 48 8B D0 4C 8B 01 41 FF 50 ?? 44 8B F0 49 8B 85 ?? ?? ?? ??";
    inline constexpr const char* modelinfo_global_rva = "0x119e5b";
    inline constexpr const char* modelinfo_global_target_rva = "0x4f5380";
    inline constexpr const char* modelinfo_global_kind = "slot";

    inline constexpr const char* enginetrace_global_module = "engine.dll";
    inline constexpr const char* enginetrace_global = "48 8B 0D ?? ?? ?? ?? 48 8D 55 ?? F3 0F 11 5C 24 ?? 4C 8D 4D ?? F3 0F 11 64 24 ?? 41 B8 03 40 00 00";
    inline constexpr const char* enginetrace_global_rva = "0x2b660";
    inline constexpr const char* enginetrace_global_target_rva = "0x4f3bd8";
    inline constexpr const char* enginetrace_global_kind = "slot";

    inline constexpr const char* cvar_global_module = "vstdlib.dll";
    inline constexpr const char* cvar_global = "48 8B 0D ?? ?? ?? ?? 48 8B 01 FF 50 ?? B0 01";
    inline constexpr const char* cvar_global_rva = "0xf074";
    inline constexpr const char* cvar_global_target_rva = "0xeab88";
    inline constexpr const char* cvar_global_kind = "slot";

    inline constexpr const char* surface_global_module = "vguimatsurface.dll";
    inline constexpr const char* surface_global = "48 8B 0D ?? ?? ?? ?? 8B D5 48 8B 01 FF 90 ?? ?? ?? ?? 48 8B F0";
    inline constexpr const char* surface_global_rva = "0x117a0";
    inline constexpr const char* surface_global_target_rva = "0x147a60";
    inline constexpr const char* surface_global_kind = "slot";

    inline constexpr const char* panel_global_module = "vgui2.dll";
    inline constexpr const char* panel_global = "48 8B 0D ?? ?? ?? ?? 4C 8D 4C 24 ?? 4C 8D 44 24 ?? 48 8B 01";
    inline constexpr const char* panel_global_rva = "0xdd4d";
    inline constexpr const char* panel_global_target_rva = "0x86b50";
    inline constexpr const char* panel_global_kind = "slot";

    inline constexpr const char* luashared_global_module = "lua_shared.dll";
    inline constexpr const char* luashared_global = "48 8B 35 ?? ?? ?? ?? 4C 89 65 ??";
    inline constexpr const char* luashared_global_rva = "0x13955";
    inline constexpr const char* luashared_global_target_rva = "0xb2c00";
    inline constexpr const char* luashared_global_kind = "slot";

} // namespace sinewave::patterns
