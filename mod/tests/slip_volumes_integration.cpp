// Headless integration fixture for the real survey slip, with synthetic terrain and no game.
// Compile with the same SDK flags and Dear ImGui objects as playtest_integration.cpp.
#include "../src/survey_design.cpp"

#define REQUIRE(expr) do { if (!(expr)) { printf("FAIL %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void IgnoreLog(const char*, const char*, ...) {}

// Match glyphs in the submitted draw list rather than logging clipped text.
static bool SlipTextVisible(const ImGuiWindow& window, const l10n::Line& line, float size) {
    auto* font = line.font ? line.font : ImGui::GetIO().Fonts->Fonts[0];
    auto* baked = font->GetFontBaked(size);
    std::vector<ImVec2> glyphs;
    for (const char* p = line.text.c_str(); *p;) {
        unsigned int codepoint;
        p += ImTextCharFromUtf8(&codepoint, p, nullptr);
        const auto* glyph = baked->FindGlyph(ImWchar(codepoint));
        if (glyph && glyph->Visible) glyphs.emplace_back(glyph->U0, glyph->V0);
    }
    const auto& vertices = window.DrawList->VtxBuffer;
    const auto& clip = window.InnerClipRect;
    for (int start = 0; start + 4 * int(glyphs.size()) <= vertices.Size; ++start) {
        size_t matched = 0;
        for (const auto uv : glyphs) {
            const int i = start + 4 * int(matched);
            const auto& v = vertices[i];
            if (v.uv.x != uv.x || v.uv.y != uv.y || !clip.Contains(v.pos) || !clip.Contains(vertices[i + 2].pos)) break;
            ++matched;
        }
        if (matched && matched == glyphs.size()) return true;
    }
    return false;
}

int main() {
    static int pressed = 0;
    static int volumeKeyReads = 0;
    static std::vector<std::string> reads;
    static std::string bankUnits,bankDefault,bankLimit;
    static std::string preset = "3 button", units, volume, languageCode, limiterSetting="hard", limiterResume="hard", limiterKey, volumeBinding="Alt+V";
    MLApi api{};
    api.Setting = [](const char*, const char* name, char* out, int n) {
        if (!strcmp(name, "readout units")) snprintf(out, n, "%s", units.c_str());
        else if (!strcmp(name,"bank units")) snprintf(out,n,"%s",bankUnits.c_str());
        else if (!strcmp(name,"bank angle deg")) snprintf(out,n,"%s",bankDefault.c_str());
        else if (!strcmp(name,"bank max deg")) snprintf(out,n,"%s",bankLimit.c_str());
        else if (!strcmp(name, "language")) snprintf(out, n, "%s", languageCode.c_str());
        else if (!strcmp(name, "volume units")) snprintf(out, n, "%s", volume.c_str());
        else if (!strcmp(name, "radial mouse")) snprintf(out, n, "%s", preset.c_str());
        else if (!strcmp(name, "excavator limiter")) snprintf(out, n, "%s", limiterSetting.c_str());
        else if (!strcmp(name, "excavator limiter resume")) snprintf(out, n, "%s", limiterResume.c_str());
        else return 0;
        return 1;
    };
    api.SetSetting = [](const char*, const char* name, const char* value) {
        if (!strcmp(name, "readout units")) units = value;
        else if (!strcmp(name,"bank units")) bankUnits=value;
        else if (!strcmp(name,"bank angle deg")) bankDefault=value;
        else if (!strcmp(name,"bank max deg")) bankLimit=value;
        else if (!strcmp(name, "language")) languageCode = value;
        else if (!strcmp(name, "volume units")) volume = value;
        else if (!strcmp(name, "excavator limiter")) limiterSetting = value;
        else if (!strcmp(name, "excavator limiter resume")) limiterResume = value;
        else return 0;
        return 1;
    };
    api.KeyPressed = [](const char*, const char* name) {
        if (limiterKey == name) { limiterKey.clear(); return 1; }
        return std::strcmp(name, "volumes") == 0 ? std::exchange(pressed, 0) : 0;
    };
    api.KeyName = [](const char*, const char* name, char* out, int size) {
        reads.push_back(name);
        if (std::strcmp(name, "volumes") == 0) {
            volumeKeyReads++;
            snprintf(out, size, "%s", volumeBinding.c_str());
        } else if (!strcmp(name,"cycle slip")) snprintf(out,size,"Ctrl+Shift+Home");
        else if (!strcmp(name,"undo edit")) snprintf(out,size,"F11");
        else if (!strcmp(name,"redo edit")) snprintf(out,size,"F12");
        else if (!strcmp(name,"select target alternate")) snprintf(out,size,"F3");
        else if (!strcmp(name,"clear target alternate")) snprintf(out,size,"F4");
        else if (!strcmp(name,"select target")) snprintf(out,size,"F5");
        else if (!strcmp(name,"clear target")) snprintf(out,size,"F6");
        else snprintf(out, size, "Ctrl+Num8");
        return 1;
    };
    api.NoticeBottom = [] { return 0.f; };
    api.Toast = [](const char*) {};
    api.Log = IgnoreLog;
    ml = &api;
    {
        const auto previous = api;
        static bool cycle = true, toggle = true, card = false;
        static bool closer = false, farther = false;
        api.KeyPressed = [](const char*, const char* name) {
            if (!strcmp(name, "minimap zoom in")) return int(std::exchange(closer, false));
            if (!strcmp(name, "minimap zoom out")) return int(std::exchange(farther, false));
            if (!strcmp(name, "show hud")) return int(std::exchange(toggle, false));
            if (!strcmp(name, "cycle slip")) return int(std::exchange(cycle, false));
            if (!strcmp(name, "show keys")) return int(std::exchange(card, false));
            return 0;
        };
        api.Setting = [](const char*, const char* name, char* out, int n) {
            if (!strcmp(name,"cycle slip")) return snprintf(out,n,"Ctrl+Shift+Home");
            if (!strcmp(name,"show hud")) return snprintf(out,n,"Ctrl+Home");
            if (!strcmp(name,"show keys")) return snprintf(out,n,"Ctrl+End");
            return 0;
        };
        REQUIRE(BindingError("show keys","Ctrl+End").empty());
        REQUIRE(BindingError("show hud","Ctrl+Home").empty());
        REQUIRE(BindingError("cycle slip","Ctrl+Shift+End").empty()); // still available as a custom binding
        REQUIRE(!BindingError("cycle slip","Ctrl+Home").empty());
        REQUIRE(!BindingError("show hud","Ctrl+Shift+Home").empty());
        REQUIRE(BindingError("cycle slip","Ctrl+Shift+Home").empty());
        REQUIRE(!BindingError("cycle slip","Ctrl+End").empty());
        REQUIRE(!BindingError("show map","Ctrl+Shift+Home").empty());
        REQUIRE(BindingError("minimap zoom in","Ctrl+=").empty());
        REQUIRE(BindingError("minimap zoom out","Ctrl+-").empty());
        Hud slip;
        const auto mapScale = g_map.ppm;
        const int radius = g_radiusIdx;
        closer = true;
        HandleMinimapKeys(false,true,true,slip.minimapZoom);
        REQUIRE(!closer && slip.minimapZoom.Current().widthM == 100);
        closer = true;
        HandleMinimapKeys(false,false,false,slip.minimapZoom);
        REQUIRE(!closer && slip.minimapZoom.Current().widthM == 100);
        g_mapOpen = farther = true;
        HandleMinimapKeys(false,false,true,slip.minimapZoom);
        REQUIRE(!farther && slip.minimapZoom.Current().widthM == 100);
        g_mapOpen = false;
        closer = true;
        HandleMinimapKeys(false,false,true,slip.minimapZoom);
        REQUIRE(slip.minimapZoom.Current().widthM == 50);
        minimap::Zoom outer;
        for (int width : {200,400,1000,2000,2000}) {
            farther = true;
            HandleMinimapKeys(false,false,true,outer);
            REQUIRE(!farther && outer.Current().widthM == width);
        }
        slip.on = false;
        HandleSlipKeys(true,true,slip.on,slip.mode);
        REQUIRE(!slip.on && !cycle && !toggle && !card && !g_keysCard && slip.mode == SlipMode::Full);
        for (auto next : {SlipMode::Lite, SlipMode::Minimap, SlipMode::Full}) {
            cycle = toggle = true;  // loader may report both edges with Shift down
            HandleSlipKeys(true,false,slip.on,slip.mode);
            REQUIRE(slip.on && slip.mode == next && !g_keysCard && !cycle && !toggle && !card);
            REQUIRE(slip.minimapZoom.Current().widthM == 50);
            slip.typing = true;
            REQUIRE(VisibleSlipMode(slip) == SlipMode::Full);
            slip.typing = false;
            g_follow = true;
            REQUIRE(VisibleSlipMode(slip) == SlipMode::Full);
            g_follow = false;
            REQUIRE(VisibleSlipMode(slip) == next);
        }
        toggle = true;
        HandleSlipKeys(false,false,slip.on,slip.mode);
        REQUIRE(!slip.on && !g_keysCard && slip.mode == SlipMode::Full);
        toggle = true;
        HandleSlipKeys(false,false,slip.on,slip.mode);
        REQUIRE(slip.on && !g_keysCard && slip.mode == SlipMode::Full);
        card = true;
        HandleSlipKeys(false,false,slip.on,slip.mode);
        REQUIRE(g_keysCard && slip.mode == SlipMode::Full);
        farther = true;
        HandleMinimapKeys(false,false,slip.on,slip.minimapZoom);
        REQUIRE(slip.minimapZoom.Current().widthM == 100 && g_map.ppm == mapScale && g_radiusIdx == radius);
        g_keysCard = false;
        api = previous;
        puts("PASS slip cycle, key card, hidden HUD, text entry and tracking overrides");
    }
    // Flower Hill #26. Only the stock carrier with its own mounted digging
    // bucket qualifies. Names alone, loose tools and other carriers do not.
    {
        using contour::Driver;
        using contour::Mode;
        std::vector<uintptr_t> site(0xE5E0/8+1), carrier(0x1070/8+1), tool(0x1060/8+1);
        uintptr_t attachment=uintptr_t(tool.data());
        g_machine=uintptr_t(carrier.data());
        g_site=uintptr_t(site.data());
        site[0xE5D8/8]=uintptr_t(&attachment);
        site.back()=1;
        tool.back()=g_machine;
        carrier.back()=attachment+0x1068;
        static const char* name="delivered_excavator_bucket";
        api.MachineName=[](uintptr_t,char* out,int n) { return snprintf(out,n,"%s",name); };
        uintptr_t mount=0;
        auto profile=[&]{return TrackingProfile(Driver::Excavator,"excavator_2",1.397f,&mount);};
        // Run the same mount check as the calibration panel and Ctrl+T.
        // Only the attachment-list layout is present in this synthetic image.
        std::vector<uint8_t> image(0x116e700);
        memcpy(image.data()+0x106118D,"\x49\x8b\x96\xe0\xe5\x00\x00",7);
        memcpy(image.data()+0x10611A4,"\x49\x8b\x86\xd8\xe5\x00\x00",7);
        memcpy(image.data()+0x10611D6,"\x4d\x8b\x07\x49\x39\x98\x60\x10\x00\x00\x75\xe7",12);
        auto oldImage=dtg::g_ib;
        auto oldBuild=dtg::g_b;
        dtg::g_ib=image.data();
        dtg::g_b=&dtg::kStaging;
        REQUIRE(grade_vehicle::MountLayout());
        auto& wizard=vehicle_wizard::ui;
        wizard={};
        wizard.machine=g_machine;
        wizard.name="excavator_2";
        wizard.model.id="excavator";
        wizard.model.revision="stock";
        wizard.model.build=dtg::g_b->id;
        calibration::StockAxes(wizard.model);
        REQUIRE(!vehicle_wizard::CheckMount()); // discard the action on a changed mount
        REQUIRE(wizard.model.attachment=="excavator_bucket" && wizard.tool==attachment);
        REQUIRE(vehicle_wizard::CheckMount() && vehicle_wizard::MountMatches());
        REQUIRE(profile().mode==Mode::Limit && mount==attachment);
        REQUIRE(TrackingProfile(Driver::Guidance,"excavator_2",1.397f).mode==Mode::Guidance);
        REQUIRE(TrackingProfile(Driver::Excavator,"loader_2",1.397f).mode==Mode::Guidance);
        wizard.model.attachment="excavator_bucket@custom";
        REQUIRE(profile().mode==Mode::Guidance);
        wizard.model.attachment="excavator_bucket";
        name="delivered_planing_bucket";
        REQUIRE(profile().mode==Mode::Guidance);
        // The game's own tools are known by name, delivered or not. The limiter stays with the digging bucket.
        REQUIRE(!vehicle_wizard::CheckMount() && wizard.tool==attachment && wizard.model.attachment=="planing_bucket");
        REQUIRE(vehicle_wizard::CheckMount() && !wizard.automatic && profile().mode==Mode::Guidance);
        name="delivered_somebody_elses_bucket";
        REQUIRE(profile().mode==Mode::Guidance);
        REQUIRE(!vehicle_wizard::CheckMount() && !wizard.tool && wizard.model.attachment.empty());
        name="delivered_excavator_bucket";
        wizard.model.revision="custom";
        // A modded carrier may name the stock bucket too, but only the stock excavator gets the limiter with it.
        REQUIRE(!vehicle_wizard::CheckMount() && wizard.tool==attachment && wizard.model.attachment=="excavator_bucket");
        REQUIRE(!wizard.automatic && profile().mode==Mode::Guidance);
        wizard.tool=0; wizard.toolName.clear();
        wizard.model.revision="stock";
        name="excavator_bucket";
        REQUIRE(!vehicle_wizard::CheckMount() && vehicle_wizard::CheckMount());
        REQUIRE(profile().mode==Mode::Limit);
        carrier.back()=0;
        REQUIRE(profile().mode==Mode::Guidance);
        REQUIRE(!vehicle_wizard::CheckMount() && !wizard.tool);
        carrier.back()=attachment+0x1068;
        name="delivered_excavator_bucket";
        REQUIRE(!vehicle_wizard::CheckMount() && vehicle_wizard::CheckMount());
        REQUIRE(profile().mode==Mode::Limit);
        uintptr_t duplicate[]={attachment,attachment};
        site[0xE5D8/8]=uintptr_t(duplicate);
        site.back()=2;
        REQUIRE(profile().mode==Mode::Guidance && !vehicle_wizard::CheckMount() && !wizard.tool);
        site.back()=1;
        REQUIRE(!vehicle_wizard::CheckMount() && vehicle_wizard::CheckMount());
        tool.back()=0;
        REQUIRE(profile().mode==Mode::Guidance);
        REQUIRE(!vehicle_wizard::CheckMount() && wizard.model.attachment=="none");
        tool.back()=g_machine;
        REQUIRE(!vehicle_wizard::CheckMount() && vehicle_wizard::CheckMount());
        REQUIRE(profile().mode==Mode::Limit && mount==attachment);
        wizard={};
        dtg::g_ib=oldImage;
        dtg::g_b=oldBuild;
        g_machine=g_site=0;
        api.MachineName=nullptr;
        puts("PASS Flower Hill stock excavator profile and unmatched attachment fallback");
    }
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(1280, 720);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;

    auto draw = [](const Hud& h) {
        ImGui::NewFrame();
        ImGui::SetNextWindowSize(ImVec2(270, 0));
        ImGui::Begin("##volume_fixture");
        const float top = ImGui::GetCursorPosY();
        DrawSlipVolumes(ImGui::GetWindowDrawList(), h);
        const float height = ImGui::GetCursorPosY() - top;
        ImGui::End();
        ImGui::Render();
        return height;
    };
    auto key = [](bool shift, bool typing = false, bool hasDesign = true) {
        pressed = 1;
        HandleVolumesKey(shift, typing, hasDesign);
    };

    Hud hud{};
    REQUIRE(draw(hud) == 0);
    key(true);
    REQUIRE(!g_volOn && !g_volDetail);
    g_cutSlope = g_fillSlope = 0;
    g_design.f.push_back({"Yard", true, {{-5, 0, 10}, {5, 0, 10}, {5, 10, 10}, {-5, 10, 10}}, 0});
    {
        View camera{};
        camera.e[1]=10; camera.e[2]=-20;
        camera.f[2]=camera.r[0]=camera.u[1]=camera.t=1;
        camera.aspect=1280./720; camera.w=1280; camera.h=720;
        ImGui::NewFrame();
        ImGui::Begin("##selection_fixture");
        auto* dl=ImGui::GetBackgroundDrawList();
        const int before=dl->VtxBuffer.Size;
        g_worldHide.Set(0,true);
        DrawSelectionTarget(camera,0,0);
        REQUIRE(dl->VtxBuffer.Size==before);
        g_worldHide.Set(0,false);
        DrawSelectionTarget(camera,0,0);
        REQUIRE(dl->VtxBuffer.Size>before);
        ImGui::End();
        ImGui::Render();
        puts("PASS selected marker on the HUD layer respects world visibility");
    }
    {
        Hud slip;
        slip.have = slip.headingOk = slip.design = slip.ground = slip.here = true;
        slip.heading = 90;
        auto render = [&] {
            for (int i=0; i<4; ++i) {
                ImGui::NewFrame();
                DrawSurveySlip(0, slip, false);
                ImGui::Render();
            }
            return ImGui::FindWindowByName("##survey_design_hud");
        };
        for (int corner=0; corner<4; ++corner) {
            slip.corner = corner;
            for (auto mode : {SlipMode::Full, SlipMode::Lite, SlipMode::Minimap}) {
                slip.mode = mode;
                const auto* window = render();
                REQUIRE(window && window->Pos.x >= 0 && window->Pos.x + window->Size.x <= io.DisplaySize.x);
                REQUIRE(window->Pos.y >= 0 && window->Pos.y + window->Size.y <= io.DisplaySize.y);
                REQUIRE((window->Pos.x > 640) == bool(corner & 1));
                if (mode == SlipMode::Full) REQUIRE(window->Size.y > 320);
                if (mode == SlipMode::Lite) REQUIRE(window->Size.y > 245 && window->Size.y < 320);
                if (mode == SlipMode::Minimap) REQUIRE(window->Size.y < 245);
            }
        }
        auto hasPad = [&] {
            char tag;
            const auto ink = mapview::FeatureCol(g_design.f.front(), &tag);
            for (const auto& v : render()->DrawList->VtxBuffer) if (v.col == ink) return true;
            return false;
        };
        REQUIRE(hasPad());
        // The pad is 30 m or more west of the player. At 50 m wide it must be clipped.
        slip.x = 35;
        REQUIRE(hasPad());
        slip.minimapZoom.Step(true,false);
        REQUIRE(!hasPad());
        slip.minimapZoom.Step(false,true);
        REQUIRE(hasPad());
        slip.x = 0;
        g_map.mapHide.Set(0,true);
        REQUIRE(!hasPad());
        g_map.mapHide.Set(0,false);
        g_worldHide.Set(0,true);
        REQUIRE(hasPad());
        g_worldHide.Set(0,false);
        g_minimapLines = false;
        REQUIRE(!SettingsSnapshot().minimapLines && !hasPad());
        g_minimapLines = true;
        slip.have = false;
        REQUIRE(!hasPad());
        {   // Other machines on the minimap: symbols at every width, names up to 400 m.
            vehicle_markers::Snapshot live;
            vehicle_markers::Machine m;
            vehicle_markers::Identify("dozer",m); m.x = 20; m.z = 10;
            live.others.push_back(m);
            auto vertices = [&](const vehicle_markers::Snapshot* v, int width, float k) {
                paper::g_k = k;
                minimap::Zoom zoom;
                while (zoom.Current().widthM < width) zoom.Step(false,true);
                ImGui::NewFrame();
                ImGui::SetNextWindowSize({270*k,300*k});
                ImGui::Begin("##minimap_fleet");
                auto* dl = ImGui::GetWindowDrawList();
                const int before = dl->VtxBuffer.Size;
                minimap::Draw(dl,218,{true,0,0,true,0},zoom.Current(),false,nullptr,g_align,g_map.mapHide,true,v);
                const int drawn = dl->VtxBuffer.Size-before;
                ImGui::End();
                ImGui::Render();
                paper::g_k = 1;
                return drawn;
            };
            for (float k : {1.f,4/3.f,2.f}) {
                const int named = vertices(&live,100,k)-vertices(nullptr,100,k);
                const int wide = vertices(&live,1000,k)-vertices(nullptr,1000,k);
                REQUIRE(named > wide && wide > 0); // 20 m away touches the arrow at 1 km and keeps its symbol under it
                live.seated = true;
                REQUIRE(vertices(&live,1000,k)-vertices(nullptr,1000,k) == wide);
                live.others[0].kind = vehicle_markers::Kind::Named; // could be the seated mod machine's own bucket
                REQUIRE(vertices(&live,1000,k) == vertices(nullptr,1000,k));
                live.others[0].kind = vehicle_markers::Kind::Dozer;
                live.seated = false;
                live.others[0].x = 300;
                const int symbol = vertices(&live,1000,k)-vertices(nullptr,1000,k);
                REQUIRE(symbol > 0 && symbol < named && vertices(&live,100,k) == vertices(nullptr,100,k));
                live.others[0].x = 20;
            }
        }
        puts("PASS survey slip layouts, map visibility, missing position and independent minimap lines");
    }
    g_proj = proj::Build(g_design, {}, 1);
    key(false, true);
    REQUIRE(!g_volOn && !pressed);
    key(false);
    REQUIRE(g_volOn && g_vol.Running() && g_volCurrent.Running());
    const float measuringHeight = draw(hud);
    REQUIRE(measuringHeight > 0);

    while (g_vol.Running()) g_vol.Step([](float x, float, float* ground) {
        *ground = x < 0 ? 12.f : 8.f;
        return true;
    }, 1000);
    while (g_volCurrent.Running()) g_volCurrent.Step([](float x, float, float* ground) {
        *ground = x < 0 ? 10.02f : 9.f;
        return x < 4;
    }, 1000);
    REQUIRE(!g_eg.Result().Valid() || g_eg.Result().Empty());
    float absent = 0;
    REQUIRE(!OriginalGround(0, 0, &absent));
    const auto baselineTime = g_vol.Result().completed;
    for (int pass = 0; pass < 5; ++pass) {
        g_map.refreshVolumes = g_map.refreshExplicit = true;
        RefreshMapVolumes();
        REQUIRE(g_vol.Done() && g_vol.Result().completed == baselineTime && g_volCurrent.Running());
        REQUIRE(g_volCurrent.Result().probes.empty());
        while (g_volCurrent.Running()) g_volCurrent.Step([pass](float x, float, float* ground) {
            *ground = pass == 4 ? (x < 0 ? 10.02f : 9.f) : 10.f;
            return pass != 4 || x < 4;
        }, 1000);
        REQUIRE(g_vol.Result().total.cut == 100 && g_vol.Result().total.fill == 100);
        if (pass != 4) REQUIRE(g_volCurrent.Result().total.fill == 0);
    }
    const auto& measured = g_volCurrent.Result();
    const auto unchanged = measured.CheckGround([](float x, float, float* y) {
        *y = x < 0 ? 10.02f : 9.f;
        return x < 4;
    }, .03);
    REQUIRE(unchanged.checked > 0 && unchanged.changed == 0);
    const auto check = measured.CheckGround([](float, float, float* y) { *y = 10.f; return true; }, .03);
    REQUIRE(check.checked == unchanged.checked && check.changed > 0 && check.changed < check.checked);
    const auto& original = g_vol.Result().total;
    const auto& current = g_volCurrent.Result().total;
    REQUIRE(original.cut == 100 && original.fill == 100);
    REQUIRE(current.cut == 0 && current.fill == 40 && current.missing == 40);
    REQUIRE(std::fabs(current.Completion() - 55.55555556) < .0001);
    const float summaryHeight = draw(hud);
    REQUIRE(summaryHeight > measuringHeight);

    g_mapOpen = true;
    key(true);
    REQUIRE(g_volDetail && !g_map.surveyOpen && g_volOn);
    const float detailHeight = draw(hud);
    REQUIRE(detailHeight > summaryHeight && detailHeight < 230);
    const auto beforeUnits = DesignSig();
    ReadUnits();
    REQUIRE(SettingsSnapshot().readoutUnits == "metric" && VolU(40) == 40);
    mapview::MapEvent change{mapview::MapEvent::Setting};
    change.name = "excavator limiter"; change.value = "Soft";
    MapEdit(change);
    REQUIRE(limiterSetting=="soft");
    change.value = "0.2"; MapEdit(change);
    REQUIRE(limiterSetting=="soft");
    change.value = "hard"; MapEdit(change);
    REQUIRE(limiterSetting=="hard" && DesignSig()==beforeUnits);
    {
        auto press = [&](const char* name, bool blocked = false) { limiterKey = name; HandleLimiterKeys(false, blocked); };
        press("toggle limiter"); REQUIRE(limiterSetting=="off" && contour::limiter==contour::Limiter::Off);
        press("toggle limiter"); REQUIRE(limiterSetting=="hard");
        for (const char* want : {"off", "soft", "hard", "off", "soft"}) { press("cycle limiter"); REQUIRE(limiterSetting==want); }
        press("toggle limiter"); REQUIRE(limiterSetting=="off" && limiterResume=="soft");
        contour::limiter = contour::ParseLimiter(limiterSetting);      // a restart reads the saved mode
        press("toggle limiter"); REQUIRE(limiterSetting=="soft" && contour::limiter==contour::Limiter::Soft);
        press("cycle limiter", true);                                  // typing drains the press
        REQUIRE(limiterSetting=="soft" && limiterKey.empty());
        HandleLimiterKeys(false, false); REQUIRE(limiterSetting=="soft");
        change.value = "off"; MapEdit(change); REQUIRE(limiterSetting=="off" && limiterResume=="soft" && !g_follow);
        change.value = "hard"; MapEdit(change); REQUIRE(limiterSetting=="hard" && limiterResume=="hard");
        REQUIRE(!mapview::BindingSpec("excavator limiter resume") && mapview::BindingSpec("toggle limiter") && mapview::BindingSpec("cycle limiter"));
        puts("PASS bucket limiter toggle, cycle, blocked presses and restored braking mode");
    }
    change.name = "language"; change.value = "DE";
    MapEdit(change); ReadLanguage();
    REQUIRE(languageCode == "de" && SettingsSnapshot().language == "de");
    REQUIRE(DesignSig() == beforeUnits && !readout::standard);
    REQUIRE(SlipVolumePair(12.5, 4).text == "Abtrag 12.5 / Auftrag 4.0 m\xC2\xB3");
    change.value = "en"; MapEdit(change); ReadLanguage();
    REQUIRE(SettingsSnapshot().language == "en" && DesignSig() == beforeUnits);
    change.value = "zh-cn";
    MapEdit(change); ReadLanguage();
    REQUIRE(languageCode == "zh-CN" && SettingsSnapshot().language == "zh-CN");
    {
        using namespace l10n;
        const Message labels[] = {SlipLite, SlipFull, SlipSurvey, SlipEast, SlipNorth, SlipGround, SlipPosition, SlipHeading, SlipMove,
            SlipElement, SlipStakeout, SlipPoint, SlipStake, SlipNone, SlipBearing, SlipDesign, SlipPointEast, SlipPointNorth,
            SlipMapKeys, SlipUnbound, SlipNumLock, SlipMapDetails, SlipSource, SlipMultiplayer, SlipProject, SlipSaved,
            SlipNewProject, SlipUnlinked, SlipDraft, SlipSetHeight, SlipTypeHint, SlipCross, SlipLevel,
            SlipUphill, SlipMore, SlipLess, SlipOn, SlipBend, SlipCurve, SlipNoCurve, SlipBank, SlipBankSet, SlipBankAuto,
            SlipBankDefault, SlipOutsideRise, SlipRadiusWarn, SlipGameMod,
            QtyEarthwork, QtyMeasureLabel, QtyWaitOriginal, QtyCutLeft, QtyFillLeft, QtySlipPair, QtyNoReadings,
            QtySlipStale, QtyOriginalCut, QtyOriginalFill, QtyOriginalNet, QtyRemaining, QtyComplete, QtyGridTooLarge,
            QtySpare, QtyShort};
        for (auto msg : labels) REQUIRE(Resolve(msg, nullptr).text == msg.text[0]); // Latin-only atlas
        REQUIRE(SlipVolumePair(12.5, 4).text == "cut 12.5 / fill 4.0 m\xC2\xB3");
        REQUIRE(SlipVolumeNet(-2).text == "2.0 m\xC2\xB3 short");
        REQUIRE(SlipVolumeNet(2).text == "2.0 m\xC2\xB3 spare");
        REQUIRE(SlipVolumeNet(-0.04).text == "0.0 m\xC2\xB3");
        REQUIRE(draw(hud) == detailHeight);
        REQUIRE(SlipKeyHint("F11", "").text == settings_spec::SlipFooter("F11", ""));
        REQUIRE(SlipMapDetails.text[0] == settings_spec::SlipMapDetailsText());
        REQUIRE(SlipProjectText("Draft").text == "Draft");
        REQUIRE(SlipBankText("level default").text == "level default");
        REQUIRE(SlipBankDetail("outside +18.0 cm at 6 m").text == "outside +18.0 cm at 6 m");
        const char* file = "C:/Windows/Fonts/msyh.ttc";
        if (GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES) {
            auto* face = io.Fonts->AddFontFromFileTTF(file, 16);
            REQUIRE(face);
            ImGui::NewFrame();
            ImGui::SetNextWindowSize(ImVec2(270, 400));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 10));
            ImGui::Begin("##localized_slip");
            for (auto msg : labels) {
                const auto resolved = Resolve(msg, nullptr);
                REQUIRE(resolved.font == face && resolved.text == msg.text[language]);
            }
            Sentence t{language};
            const auto pair = SlipVolumePair(12.5, 4);
            REQUIRE(pair.font == face && pair.text == t(QtySlipPair, {"12.5", "4.0", "m\xC2\xB3"}));
            REQUIRE(SlipVolumeNet(2).text == t(QtyNetValue, {"2.0", VolUnit(), t(QtySpare)}));
            REQUIRE(SlipVolumeNet(-2).text == t(QtyNetValue, {"2.0", VolUnit(), t(QtyShort)}));
            REQUIRE(SlipVolumeNet(0).text == "0.0 m\xC2\xB3");
            { paper::Font f(face, paper::kLabel * 0.95f); REQUIRE(ImGui::CalcTextSize(t(QtyMeasureLabel).c_str()).x <= 92); }
            REQUIRE(SlipKeyHint("F11 / Pad X", "").text == t(SlipMapKeys, {"F11 / Pad X", t(SlipUnbound)}));
            REQUIRE(SlipKeyHint("\xef\xbf\xbf", "").text == settings_spec::SlipFooter("\xef\xbf\xbf", ""));
            REQUIRE(SlipProjectText("Draft").text == t(SlipDraft));
            REQUIRE(SlipProjectText("Saved project").text == t(SlipSaved));
            REQUIRE(SlipProjectText("future status").text == "future status");
            REQUIRE(SlipBankText("level default").text == t(SlipLevel) + " " + t(SlipBankDefault));
            REQUIRE(SlipBankText("3.4\xc2\xb0 set").text == "3.4\xc2\xb0 " + t(SlipBankSet));
            REQUIRE(SlipBankDetail("outside +18.0 cm at 6 m").text == t(SlipOutsideRise, {"18.0 cm", "6 m"}));
            REQUIRE(SlipBankDetail("R below min for 40 mph (R min 120 ft)").text == t(SlipRadiusWarn, {"40 mph", "120 ft"}));
            REQUIRE(SlipBankDetail("unknown warning").text == "unknown warning");
            auto* dl = ImGui::GetWindowDrawList();
            Hud at{};
            const float stride = 22 + ImGui::GetStyle().ItemSpacing.y;
            float top = ImGui::GetCursorPosY();
            DrawSlipReadings(dl, at, true);
            REQUIRE(ImGui::GetCursorPosY() - top == 2 * stride);
            at.have = at.ground = at.headingOk = at.headingTravel = true;
            at.x = 123.456; at.z = 654.321; at.elev = 10.25f; at.heading = 315;
            top = ImGui::GetCursorPosY();
            DrawSlipReadings(dl, at, false);
            REQUIRE(ImGui::GetCursorPosY() - top == 2 * stride);
            top = ImGui::GetCursorPosY();
            DrawSlipReadings(dl, at, true);
            Row(dl, SlipDesign, "12.345");
            Row(dl, SlipPointEast, "-12345.67");
            Row(dl, SlipPointNorth, "12345.67");
            REQUIRE(ImGui::GetCursorPosY() - top == 7 * stride);
            ToStake(dl, at);
            for (bool expanded : {false, true}) {
                const char* id = expanded ? "[-] LESS POINT INFO##slipex" : "[+] MORE POINT INFO##slipex";
                const auto caption = expanded ? SlipLess : SlipMore;
                const float width = ImGui::GetContentRegionAvail().x;
                { paper::Font f(face, paper::kSmall); REQUIRE(ImGui::CalcTextSize(caption.text[language]).x <= width); }
                mapview::SlipButton(id, caption, width, expanded, 20);
                REQUIRE(ImGui::GetItemID() == ImGui::GetID(id));
            }
            ImGui::End();
            ImGui::PopStyleVar();
            ImGui::Render();
            const float chineseDetail = draw(hud);
            REQUIRE(chineseDetail > 0 && chineseDetail < 230);
            hud.volFeatOn = true;
            strcpy_s(hud.volFeat, "Yard {0} 50%");
            REQUIRE(draw(hud) > chineseDetail);
            hud.volFeatOn = false;
            key(true);
            REQUIRE(!g_volDetail && draw(hud) < chineseDetail);
            key(true);
            REQUIRE(g_volDetail && draw(hud) == chineseDetail);
            g_yd3 = true;
            REQUIRE(SlipVolumePair(0, 40).text == t(QtySlipPair, {"0.0", "52.3", "yd\xC2\xB3"}));
            g_yd3 = false;
            REQUIRE(DesignSig() == beforeUnits && current.fill == 40);
            puts("PASS Chinese slip labels, fallback and row fit with Microsoft YaHei");
            // French runs longer than English. Its row names must leave room for a value on the 270 px slip.
            const int held = language;
            language = settings_spec::LanguageIndex("fr");
            REQUIRE(language > 0);
            ImGui::NewFrame();
            for (auto msg : labels) {
                if (strchr(msg.text[0], '{')) continue;   // filled values drop to their own line and wrap
                // SlipNote wraps this one. The others share a row with a value, or are longer than a row in English too.
                const bool note = msg.text[0] == QtyGridTooLarge.text[0];
                paper::Font f(face, paper::kLabel * 0.95f);
                const float english = ImGui::CalcTextSize(msg.text[0]).x;
                REQUIRE(note || english > 242 || ImGui::CalcTextSize(msg.text[language]).x <= std::max(190.f, english));
            }
            { paper::Font f(face, paper::kLabel * 0.95f); REQUIRE(ImGui::CalcTextSize(QtyMeasureLabel.text[language]).x <= 92); }
            for (auto msg : {SlipMore, SlipLess}) { paper::Font f(face, paper::kSmall); REQUIRE(ImGui::CalcTextSize(msg.text[language]).x <= 242); }
            ImGui::Render();
            REQUIRE(draw(hud) <= chineseDetail * 1.3f);
            puts("PASS French slip labels fit");
            language = held;
        }
    }
    {
        using namespace l10n;
        const ImVec2 display = io.DisplaySize;
        io.DisplaySize = {1280, 800};
        const auto savedProject = std::exchange(g_projectPath, "fixture.snd");
        const bool independent = std::exchange(g_independent, true);
        const bool mapOpen = g_mapOpen;
        // Fixture data mirrors the three warnings and larger amounts from the 1280x800 run.
        auto& orig = const_cast<vol::Totals&>(g_vol.Result().total);
        auto& rem = const_cast<vol::Totals&>(g_volCurrent.Result().total);
        const auto originalTotals = orig, remainingTotals = rem;
        orig.cut = 15128; orig.fill = 29114.1; orig.missing = 42; orig.missingBand = 15397; orig.clipped = 227;
        rem.cut = 15140.5; rem.fill = 29129; rem.missing = 42; rem.missingBand = 15397; rem.clipped = 226;
        rem.cells = 1042; rem.onGrade = 3;
        const auto reach = std::exchange(g_volParams.maxReach, 15.2);
        Hud slip;
        slip.have = slip.headingOk = slip.design = slip.ground = slip.here = true;
        slip.vol = 2;
        slip.heading = 42; slip.dist = 8.31; slip.bearing = 144; slip.sy = 31.398 * 0.3048;
        strcpy_s(slip.stakeName, "R03 Road 4/11 ID 24");
        strcpy_s(slip.volFeat, "R03 Road");
        slip.fcut = 0; slip.ffill = 362.5;
        auto render = [&](bool free) {
            for (int frame = 0; frame < 3; ++frame) {
                ImGui::NewFrame(); DrawSurveySlip(0, slip, free); ImGui::Render();
            }
            return ImGui::FindWindowByName("##survey_design_hud");
        };
        g_mapOpen = true;
        render(true); // The player has already opened the map in the recorded run.
        g_mapOpen = false;
        const int zh = language;
        const bool chineseAvailable = Resolve(QtyEarthwork, nullptr).font != nullptr;
        const int de = settings_spec::LanguageIndex("de");
        for (int locale : {0, de, zh}) {
            if (locale == zh && !chineseAvailable) continue;
            language = locale;
            readout::standard = true; // feet and cubic metres in both captures
            const auto fallback = Format(SlipMapDetails, nullptr);
            const Line oldEscape{"Esc", fallback.font};
            auto checkSlip = [&](ImVec2 size, bool selected, bool detail, bool during) {
                io.DisplaySize = size;
                volumeBinding = "Ctrl+B";
                const auto* window = render(false);
                REQUIRE(window && window->Pos.y + window->Size.y <= size.y && window->Scroll.y == 0);
                if (size.y == 800 && (detail || selected)) REQUIRE(window->ScrollbarY);
                if (size.y == 1080 && !detail) REQUIRE(!window->ScrollbarY);
                const auto hint = detail ? SlipUseSummary : SlipHideQuantities;
                const auto key = detail ? "Ctrl+Shift+B" : "Ctrl+B";
                REQUIRE(SlipTextVisible(*window, window->ScrollbarY ? Format(hint, nullptr, {key}) : fallback, paper::kSmall));
                REQUIRE(!SlipTextVisible(*window, oldEscape, paper::kSmall));
                REQUIRE(SlipTextVisible(*window, mapview::PlayerNotice(slip.msg, nullptr), paper::kSmall) == during);
                const float valueSize = paper::kMono * 1.1f;
                REQUIRE(SlipTextVisible(*window, Format(QtyComplete, nullptr), paper::kCaps));
                REQUIRE(SlipTextVisible(*window, {"0.3 %", nullptr}, valueSize));
                if (detail) {
                    for (auto caption : {QtyOriginalCut, QtyOriginalFill, QtyOriginalNet, QtyRemaining})
                        REQUIRE(SlipTextVisible(*window, Format(caption, nullptr), paper::kCaps));
                    REQUIRE(SlipTextVisible(*window, SlipVolumePair(rem.cut, rem.fill), valueSize));
                    if (selected) REQUIRE(SlipTextVisible(*window, {slip.volFeat, nullptr}, paper::kCaps));
                } else {
                    for (auto caption : {QtyCutLeft, QtyFillLeft})
                        REQUIRE(SlipTextVisible(*window, Format(caption, nullptr), paper::kCaps));
                    for (auto amount : {"15140.5 m\xC2\xB3", "29129.0 m\xC2\xB3"})
                        REQUIRE(SlipTextVisible(*window, {amount, nullptr}, valueSize));
                    if (selected) {
                        REQUIRE(SlipTextVisible(*window, {slip.stakeName, nullptr}, valueSize));
                        REQUIRE(SlipTextVisible(*window, {"27.26 ft", nullptr}, paper::kMono * 1.5f));
                        REQUIRE(SlipTextVisible(*window, Format(SlipDesign, nullptr), paper::kCaps));
                        REQUIRE(SlipTextVisible(*window, {"31.398", nullptr}, valueSize));
                    } else REQUIRE(SlipTextVisible(*window, Format(SlipNone, nullptr), valueSize));
                    REQUIRE(SlipTextVisible(*window, Format(SlipOnGrade, nullptr), valueSize));
                }
                int warnings = 0;
                mapview::VolumeCoverageNotes(mapview::ReadVolumeCoverage(g_vol), mapview::ReadVolumeCoverage(g_volCurrent),
                    g_volParams.maxReach, detail, [&](const Line& line) {
                        if (SlipTextVisible(*window, line, paper::kSmall)) ++warnings;
                    });
                if (warnings != 3) printf("%d warnings, locale %d, height %.0f, selected %d, detail %d, notice %d\n",
                    warnings, locale, size.y, selected, detail, during);
                REQUIRE(warnings == 3);
                if (window->ScrollbarY) {
                    volumeBinding = "F11";
                    REQUIRE(SlipTextVisible(*render(false), Format(hint, nullptr, {detail ? "Shift+F11" : "F11"}), paper::kSmall));
                    volumeBinding = "none";
                    REQUIRE(SlipTextVisible(*render(false), fallback, paper::kSmall));
                }
                return 0;
            };
            for (bool selected : {true, false}) {
                slip.stakeSel = slip.volFeatOn = selected;
                for (bool detail : {true, false}) {
                    g_volDetail = detail;
                    strcpy_s(slip.msg, (detail ? QtyDetailed : QtyMeasuringGround).text[0]);
                    for (bool during : {true, false}) {
                        slip.msgUntil = during ? GetTickCount64() + 60000 : 0;
                        for (ImVec2 size : {ImVec2(1280, 800), ImVec2(1920, 1080)}) {
                            REQUIRE(checkSlip(size, selected, detail, during) == 0);
                        }
                    }
                }
                // On a shorter window the summary can overflow even without a selected point.
                io.DisplaySize = {1280, 640};
                slip.msgUntil = GetTickCount64() + 60000;
                volumeBinding = "Shift+F11 / Ctrl+F10";
                const auto* window = render(false);
                REQUIRE(window->ScrollbarY);
                REQUIRE(SlipTextVisible(*window, Format(SlipHideQuantities, nullptr, {"Ctrl+F10"}), paper::kSmall));
                REQUIRE(!SlipTextVisible(*window, oldEscape, paper::kSmall));
                for (const char* unavailable : {"none", "Shift+F11"}) {
                    volumeBinding = unavailable;
                    REQUIRE(SlipTextVisible(*render(false), fallback, paper::kSmall));
                }
                io.DisplaySize.y = 800;
            }
            volumeBinding = "Ctrl+B";
            slip.volStale = true;
            REQUIRE(SlipOverflowHint(slip).text == fallback.text);
            slip.volStale = false;
            slip.vol = 1;
            REQUIRE(SlipOverflowHint(slip).text == fallback.text);
            slip.vol = 2;
            slip.typing = true;
            REQUIRE(SlipOverflowHint(slip).text == fallback.text);
            slip.typing = false;
        }
        volumeBinding = "Alt+V";
        slip.stakeSel = slip.volFeatOn = true;
        for (bool detail : {false, true}) {
            g_volDetail = detail;
            auto* window = render(true);
            ImGui::SetScrollY(window, window->ScrollMax.y);
            REQUIRE(render(true)->Scroll.y > 0);
            REQUIRE(render(false)->Scroll.y == 0);
        }
        // The slip and map translate the original clear notice at draw time.
        slip.stakeSel = slip.volFeatOn = false;
        for (bool project : {true, false}) {
            g_independent = project;
            g_stake = 3;
            ClearPointSelection();
            const char* english = project ? "No S&D point selected" : "No stake selected";
            REQUIRE(g_stake == kNoStake && !strcmp(g_hud.msg, english));
            const auto* caption = FindCaption(g_hud.msg);
            REQUIRE(caption && caption->text[zh] && strcmp(caption->text[zh], english));
            strcpy_s(slip.msg, g_hud.msg);
            for (int locale : {de, zh, 0}) {
                language = locale;
                const auto notice = mapview::PlayerNotice(slip.msg, nullptr);
                REQUIRE(notice.text == caption->text[locale == zh && !chineseAvailable ? 0 : locale]);
                const auto* cleared = render(false);
                REQUIRE(cleared && SlipTextVisible(*cleared, notice, paper::kSmall));
            }
        }
        g_volParams.maxReach = reach;
        orig = originalTotals; rem = remainingTotals;
        g_projectPath = savedProject;
        g_independent = independent; g_mapOpen = mapOpen;
        language = zh; readout::standard = false; io.DisplaySize = display;
        puts("PASS compact slip quantities, warnings and current keyboard guidance in detail and summary");
    }
    change.value = "unknown"; MapEdit(change);
    REQUIRE(languageCode == "zh-CN" && DesignSig() == beforeUnits);
    languageCode = "unsupported"; ReadLanguage();
    REQUIRE(SettingsSnapshot().language == "en" && !readout::standard);
    REQUIRE(!strcmp(l10n::Resolve(l10n::SlipDesign, nullptr).text, "DESIGN") && DesignSig() == beforeUnits);
    REQUIRE(!readout::bankPercent && SettingsSnapshot().bankUnits=="degrees");
    const auto undoBefore=g_undo.Size(),redoBefore=g_redo.Size();
    const auto editorBefore=independent::Encode(g_editor.project);
    change.name="bank units"; change.value="percent"; MapEdit(change);
    REQUIRE(bankUnits=="percent" && bankDefault.empty() && bankLimit.empty());
    readout::bankPercent=false; ReadUnits(); // simulate a fresh process reading persisted settings
    REQUIRE(readout::bankPercent && SettingsSnapshot().bankUnits=="percent");
    REQUIRE(DesignSig()==beforeUnits && independent::Encode(g_editor.project)==editorBefore);
    REQUIRE(g_undo.Size()==undoBefore && g_redo.Size()==redoBefore);
    change.slopePercent=true;
    for (auto name:{"bank angle deg","bank max deg"}) {
        change.name=name; change.value="6"; MapEdit(change);
        REQUIRE(std::fabs(BankSettingPct(name,"unused",0)-6)<1e-12);
        change.value="101"; MapEdit(change);
        REQUIRE(std::fabs(BankSettingPct(name,"unused",0)-6)<1e-12);
    }
    const auto stored=bankDefault;
    change.slopePercent=false; change.name="bank units"; change.value="degrees"; MapEdit(change);
    ReadUnits();
    REQUIRE(!readout::bankPercent && bankDefault==stored && bankLimit==stored);
    REQUIRE(DesignSig()==beforeUnits && g_undo.Size()==undoBefore && g_redo.Size()==redoBefore);
    change.name = "readout units"; change.value = "Standard";
    MapEdit(change);
    REQUIRE(units == "standard");
    ReadUnits();
    REQUIRE(SettingsSnapshot().readoutUnits == "standard" && SettingsSnapshot().volumeUnits == "auto");
    REQUIRE(DesignSig() == beforeUnits && current.fill == 40);
    REQUIRE(std::strcmp(VolUnit(), "yd\xC2\xB3") == 0);
    REQUIRE(std::fabs(VolU(current.fill) - 52.3180248) < .0001);
    REQUIRE(draw(hud) > summaryHeight);
    ApplySetting("volume units", "m3"); ReadUnits();
    REQUIRE(VolU(40) == 40 && readout::standard);
    ApplySetting("readout units", "metric"); ApplySetting("volume units", "yd3"); ReadUnits();
    REQUIRE(!readout::standard && VolU(40) > 52);
    ApplySetting("volume units", "auto"); ReadUnits();
    REQUIRE(VolU(40) == 40 && DesignSig() == beforeUnits);
    key(true);
    REQUIRE(!g_volDetail && draw(hud) == summaryHeight);

    g_design.f[0].pts[0].y = 10.5;
    g_proj = proj::Build(g_design, {}, 1);
    hud.volStale = true;
    REQUIRE(draw(hud) > summaryHeight);
    key(false);
    REQUIRE(g_volOn && g_vol.Running() && g_volSig == DesignSig());
    key(false, false, false);
    REQUIRE(!g_volOn && !g_vol.Running() && !g_volCurrent.Running());
    REQUIRE(draw(hud) == 0);

    g_cutSlope = 2;
    g_slopeReach = 2;
    key(false);
    while (g_vol.Running()) g_vol.Step([](float x, float, float* ground) {
        *ground = 15.f;
        return x < 6;
    }, 1000);
    while (g_volCurrent.Running()) g_volCurrent.Step([](float x, float, float* ground) {
        *ground = 16.f;
        return x > -5.5f;
    }, 1000);
    const auto origCoverage = mapview::ReadVolumeCoverage(g_vol);
    const auto nowCoverage = mapview::ReadVolumeCoverage(g_volCurrent);
    REQUIRE(origCoverage.ready && nowCoverage.ready);
    REQUIRE(origCoverage.missingFootprint == 0 && nowCoverage.missingFootprint == 0);
    REQUIRE(origCoverage.missingSlopeBand && nowCoverage.missingSlopeBand > origCoverage.missingSlopeBand);
    REQUIRE(origCoverage.clippedSlopeBand && nowCoverage.clippedSlopeBand);
    std::vector<std::string> notes;
    auto note = [&](const l10n::Line& line) { notes.push_back(line.text); };
    mapview::VolumeCoverageNotes(origCoverage, nowCoverage, g_slopeReach, true, note);
    REQUIRE(notes.size() == 2 && notes[0].starts_with("Slope search-band readings missing"));
    REQUIRE(notes[0].find("orig. " + std::to_string(origCoverage.missingSlopeBand)) != std::string::npos);
    REQUIRE(notes[0].find("now " + std::to_string(nowCoverage.missingSlopeBand)) != std::string::npos);
    REQUIRE(notes[1].starts_with("Slope cells clipped at 2 m"));
    notes.clear();
    mapview::VolumeCoverageNotes({}, {true, 5, 0, 0}, g_slopeReach, true, note);
    REQUIRE(notes.size() == 1 && notes[0] == "Footprint readings missing (now 5).");
    hud.vol = 2;
    evidence::Object snapshot;
    AddVolumeSnapshot(snapshot, hud);
    const std::string json = snapshot.Json();
    REQUIRE(json.find("\"missing\":0") != std::string::npos);
    REQUIRE(json.find("\"original\":{\"missing_footprint\":0,\"missing_slope_band\":" +
        std::to_string(origCoverage.missingSlopeBand) + ",\"clipped_slope_band\":" +
        std::to_string(origCoverage.clippedSlopeBand)) != std::string::npos);
    REQUIRE(json.find("\"current\":{\"missing_footprint\":0,\"missing_slope_band\":" +
        std::to_string(nowCoverage.missingSlopeBand) + ",\"clipped_slope_band\":" +
        std::to_string(nowCoverage.clippedSlopeBand)) != std::string::npos);
    REQUIRE(draw(hud) > measuringHeight);

    for (const ImVec2 display : {ImVec2(2560, 1440), ImVec2(660, 900)}) {
        io.DisplaySize = display;
        volumeKeyReads = 0;
        for (int frame = 0; frame < 2; ++frame) {
            ImGui::NewFrame();
            KeysCard(310, 55);
            ImGui::Render();
        }
        REQUIRE(volumeKeyReads == 4);
        const auto* card = ImGui::FindWindowByName("##survey_design_keys");
        REQUIRE(card && card->Pos.x >= 0 && card->Pos.x + card->Size.x <= display.x);
    }

    REQUIRE(KeyCardBinding("volumes",nullptr,false)=="Alt+V");
    REQUIRE(KeyCardBinding("volumes",nullptr,true)=="Alt+Shift+V");
    REQUIRE(KeyCardBinding("undo edit",nullptr,false)=="F11" && KeyCardBinding("redo edit",nullptr,false)=="F12");
    REQUIRE(KeyCardBinding("select target alternate",nullptr,false)=="F3");
    REQUIRE(KeyCardBinding(nullptr,"Right mouse",false)=="Right mouse");
    {
        const auto saved = g_controllers.bindings;
        const controller::Button one{"00112233445566778899AABBCCDDEE00",20}, two{"00112233445566778899AABBCCDDEEFF",20};
        g_controllers.bindings = {};
        REQUIRE(g_controllers.bindings.Assign("volumes",two.Encode()).empty());
        REQUIRE(KeyCardBinding("volumes",nullptr,true)=="Alt+Shift+V / Shift+Button 21");
        REQUIRE(g_controllers.bindings.Assign("undo edit",one.Encode()).empty());
        REQUIRE(KeyCardBinding("volumes",nullptr,true)=="Alt+Shift+V / Shift+Stick 2 Button 21");
        REQUIRE(KeyCardBinding("undo edit",nullptr,false)=="F11 / Stick 1 Button 21");
        // Other on-screen hints keep the short name.
        REQUIRE(CurrentKey("undo edit")=="F11 / Button 21");
        g_controllers.bindings = saved;
    }

    // Cycling from either input path announces the active source's terms.
    for (bool project : {false, true}) {
        g_independent = project;
        g_detail = kFull;
        g_world = false;
        MapEdit(mapview::MapEvent{mapview::MapEvent::CycleWorldDetail});
        REQUIRE(g_world && !strcmp(g_hud.msg, project ? "World: points only" : "World: stakes only"));
        REQUIRE(!strcmp(WorldDetailName(true), project ? "points" : "stakes"));
        CycleWorldDetail();
        REQUIRE(!strcmp(WorldDetailName(), "lines only"));
        CycleWorldDetail();
        REQUIRE(!strcmp(g_hud.msg, "World: alignment only") && !strcmp(WorldDetailName(true), "alignment"));
        MapEdit(mapview::MapEvent{mapview::MapEvent::CycleWorldDetail});
        REQUIRE(!strcmp(g_hud.msg, "World: road only") && !strcmp(WorldDetailName(true), "road"));
        CycleWorldDetail();
        REQUIRE(!strcmp(g_hud.msg, project ? "World: focus on the selected element" : "World: focus on the selected colour"));
        REQUIRE(!strcmp(WorldDetailName(true), "focus"));
    }
    // Both key references use the same source rules. Capture the names the
    // actual HUD requests from the loader, including each on-foot preset.
    for (bool project : {false,true}) for (const char* mouse : {"3 button", "5 button", "right mouse"}) {
        preset = mouse; g_independent = project; io.DisplaySize = ImVec2(2560,1440);
        reads.clear();
        std::string labels;
        for (int page=0; page<3; ++page) {
            g_keyPage = page;
            ImGui::NewFrame(); ImGui::LogToBuffer(); KeysCard(310,55);
            labels += ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish(); ImGui::Render();
        }
        auto has = [&](const char* name) { return std::find(reads.begin(),reads.end(),name) != reads.end(); };
        for (const char* name : {"grade road","snap to curve","snap to edge","loop road"})
            REQUIRE(has(name));
        for (const char* name : {"place curve sticks", "loop stick later", "export design", "import design"})
            REQUIRE(has(name));
        REQUIRE(has("group owners") == !project);
        REQUIRE(has("bake bank to pad") && has("undo edit") && has("redo edit") && has("volumes"));
        REQUIRE(has("radial key") && has("cycle slip"));
        REQUIRE(has("select target") == (preset == "5 button") && has("clear target") == (preset == "5 button"));
        REQUIRE(has("select target alternate") == (preset != "5 button"));
        REQUIRE(has("clear target alternate") == (preset == "3 button"));
        REQUIRE(labels.find(project ? "EDIT POINTS" : "EDIT STICKS") != std::string::npos);
        REQUIRE(labels.find(project ? "POINTS & PICKING" : "STAKEOUT & PICKING") != std::string::npos);
        REQUIRE(labels.find("RADIAL ON FOOT") != std::string::npos);
        REQUIRE(labels.find("S&D POINTS") < labels.find("ROAD CURVES"));
        REQUIRE(labels.find("RADIAL ON FOOT") < labels.find("ROAD CURVES"));
        for (const auto name : {"choose machine","return to machine","cycle machine forward","cycle machine backward",
                                "machine inspector","radius up","radius down","debug bookmark","minimap zoom in","minimap zoom out"})
            REQUIRE(has(name));
        REQUIRE(has("zero stake road") == !project);
        REQUIRE((labels.find("SHARE & MP") != std::string::npos) == !project);
    }
    g_independent = false;
    // Areas stay whole with a gap between them. Only one taller than a column splits.
    {
        const std::vector<std::vector<float>> areas{std::vector<float>(6,kKeyRowH),std::vector<float>(10,kKeyRowH),
            std::vector<float>(5,kKeyRowH),std::vector<float>(30,kKeyRowH),std::vector<float>(2,kKeyRowH)};
        const float height = 400;
        const auto slots = KeyCardLayout(areas,2,height);
        std::vector<int> headings(areas.size()), rows(areas.size());
        for (size_t i=0; i<slots.size(); ++i) {
            const auto& s = slots[i];
            REQUIRE(s.column >= 0 && s.column < 2 && s.y + (s.row<0 ? kKeyHeadH : kKeyRowH) <= height);
            if (s.row < 0) ++headings[s.area]; else REQUIRE(s.row == rows[s.area]++);
            if (!i) { REQUIRE(!s.page && !s.column && s.y == 0 && s.row == -1); continue; }
            const auto& before = slots[i-1];
            const bool same = before.page == s.page && before.column == s.column;
            if (!same) REQUIRE(s.y == 0 && s.row == -1);
            else REQUIRE(s.y == before.y + (before.row<0 ? kKeyHeadH : kKeyRowH) + (before.area != s.area ? kKeyAreaGap : 0));
        }
        for (size_t a=0; a<areas.size(); ++a) {
            REQUIRE(rows[a] == int(areas[a].size()));
            REQUIRE(a == 3 ? headings[a] > 1 : headings[a] == 1);
        }
        REQUIRE(KeyCardLayout({},2,height).empty());
    }
    // The card is click-through, so all its content must fit without scrolling.
    // Check both anchor sides, all presets and both sources at common UI scales.
    const auto originalSpacing = ImGui::GetStyle().ItemSpacing;
    for (const auto [display,scale] : {
            std::pair{ImVec2(1280,720),.667f}, std::pair{ImVec2(1280,720),.8f},
            std::pair{ImVec2(1280,720),.85f}, std::pair{ImVec2(1280,720),1.f},
            std::pair{ImVec2(1280,800),1.f}, std::pair{ImVec2(1920,1080),1.f},
            std::pair{ImVec2(2560,1440),1.25f}, std::pair{ImVec2(2560,1440),1.333f},
            std::pair{ImVec2(660,900),1.f}}) {
        ImGui::GetStyle().ItemSpacing = ImVec2(std::round(8*scale),std::round(6*scale));
        paper::g_k=scale; io.DisplaySize=display;
        for (bool project : {false,true}) for (const char* mouse : {"3 button","5 button","right mouse"}) for (bool right : {false,true}) {
            preset=mouse; g_independent=project;
            const float x=right ? display.x-(18+270+12+kKeysCardW)*scale : (18+270+12)*scale;
            REQUIRE(KeysCardTop(180*scale) >= 192*scale);
            for (int i=0;i<3;++i) { ImGui::NewFrame(); KeysCard(x,KeysCardTop(0)); ImGui::Render(); }
            const auto* card=ImGui::FindWindowByName("##survey_design_keys");
            REQUIRE(card && (card->Flags & ImGuiWindowFlags_NoInputs) == ImGuiWindowFlags_NoInputs);
            // Loader 4.0.6 Toast() draws its top-centred paper at 90 units.
            REQUIRE(card->Pos.y >= std::floor(90*scale) + std::ceil(paper::kCaps*scale) + 26*scale + 6*scale);
            REQUIRE(card->Pos.x >= 0 && card->Pos.x+card->Size.x <= display.x+1);
            if (card->Pos.y + card->ContentSize.y + 20*scale > display.y+1)
                printf("Key card bottom %.1f at %.0fx%.0f, scale %.3f, project %d, %s\n",
                    card->Pos.y + card->ContentSize.y + 20*scale,display.x,display.y,scale,project,mouse);
            REQUIRE(card->Pos.y + card->ContentSize.y + 20*scale <= display.y+1);
        }
    }
    ImGui::GetStyle().ItemSpacing = originalSpacing;
    paper::g_k=1; g_independent=false;

    // Flower Hill R01. The final pass still has a visible grid, even at zero offset.
    g_independent = g_world = true;
    g_design = {};
    g_pass = {};
    g_pass.source = std::make_shared<trial::Run>(trial::Run{g_site,0,{}});
    g_pass.name = "R01";
    g_pass.revision = g_geomRev;
    g_pass.scan.done = true;
    g_pass.scan.lines.push_back({{-3,20,0},{3,20,0},0});
    g_pass.scan.maxCut = 6.2420998176114075;
    REQUIRE(g_pass.plan.Start(.5,g_pass.scan.maxCut));
    const View view{{0,0,0},{0,0,1},{1,0,0},{0,1,0},1,1,600,600};
    for (int step : {0,12,11}) {
        g_pass.plan.Step(step-g_pass.plan.index);
        for (bool visible : {true,false}) {
            g_pass.working = visible;
            ImGui::NewFrame();
            auto* dl = ImGui::GetBackgroundDrawList();
            const int before = dl->VtxBuffer.Size;
            DrawWorldScene(dl,view,g_site,SIZE_MAX,0);
            REQUIRE((dl->VtxBuffer.Size > before) == visible);
            ImGui::Begin("##pass_fixture");
            ImGui::LogToBuffer();
            DrawPassControls();
            const std::string labels = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            REQUIRE(labels.find("Pass "+std::to_string(step+1)+" of 13") != std::string::npos);
            REQUIRE((labels.find("Target at finished grade") != std::string::npos) == (step==12));
            ImGui::End();
            ImGui::Render();
        }
    }
    puts("PASS current pass grid and dialog at first, finished and previous grades");
    {
        // The cab has no pointer for Previous and Next pass, so the slip names their shortcuts.
        const auto keyName = api.KeyName;
        static std::string passNext, passPrevious;
        api.KeyName = [](const char*,const char* name,char* out,int n) {
            const std::string_view key(name);
            return snprintf(out,n,"%s",key=="pass next" ? passNext.c_str() : key=="pass previous" ? passPrevious.c_str() : "");
        };
        g_design.f = {{"R01",false,{{0,0,20,20,1,1},{0,50,20,20,2,2}},0}};
        g_pass.source = std::make_shared<trial::Run>(trial::Run{g_site,0,{}});
        g_stake = 0;
        REQUIRE(g_pass.Ready() && g_pass.Matches(0) && !g_follow);
        Hud slip;
        slip.have = true;
        auto shows = [&](l10n::Message text, bool pointer = false) {
            for (int i=0;i<3;++i) { ImGui::NewFrame(); DrawSurveySlip(0,slip,pointer); ImGui::Render(); }
            const auto* window = ImGui::FindWindowByName("##survey_design_hud");
            return window && SlipTextVisible(*window,l10n::Format(text,nullptr),paper::kCaps);
        };
        passNext = "Alt+."; passPrevious = "Alt+,";
        g_pass.plan.index = 0;
        REQUIRE(shows(l10n::SlipNextPass) && !shows(l10n::SlipPreviousPass));
        auto* cab = ImGui::FindWindowByName("##survey_design_hud");
        REQUIRE(SlipTextVisible(*cab,{PassHeight(1)+"  Alt+.",nullptr},paper::kMono*1.1f));
        g_pass.plan.index = 5;
        REQUIRE(shows(l10n::SlipNextPass) && shows(l10n::SlipPreviousPass));
        REQUIRE(!shows(l10n::SlipNextPass,true) && !shows(l10n::SlipPreviousPass,true)); // the buttons are back
        passNext = "none"; passPrevious = "F11";
        REQUIRE(!shows(l10n::SlipNextPass) && shows(l10n::SlipNextTarget) && shows(l10n::SlipPreviousPass));
        REQUIRE(SlipTextVisible(*cab,{PassHeight(4)+"  F11",nullptr},paper::kMono*1.1f));
        g_stake = kNoStake;
        REQUIRE(!shows(l10n::SlipPreviousPass));
        g_stake = 0;
        g_pass.plan.Finish();
        REQUIRE(!shows(l10n::SlipNextPass) && shows(l10n::SlipPreviousPass));
        g_follow = true;
        REQUIRE(!shows(l10n::SlipNextPass) && !shows(l10n::SlipPreviousPass));
        g_follow = false;
        passNext = passPrevious = "none";
        REQUIRE(!shows(l10n::SlipNextPass) && !shows(l10n::SlipPreviousPass));
        api.KeyName = keyName;
        puts("PASS the slip shows pass shortcuts only when they can be used");
    }
    {
        // Exercise the real map popup with synthetic surfaces and ImGui activations.
        const auto unitsBefore = readout::standard;
        readout::standard = false;
        g_curves = true;
        g_design.f[0].elementId = 1;
        g_bank.resize(1);
        g_bank[0].feature = 0;
        g_bank[0].area = 0;
        g_bank[0].total = 50;
        g_pass.source = std::make_shared<trial::Run>(trial::Run{g_site,0,g_bank[0]});
        g_pass.element = 1;
        g_pass.working = g_pass.finished = true;
        g_pass.scan.maxCut = 2.2;
        REQUIRE(g_pass.plan.Start(.5,2.2));
        g_pass.plan.index = 3;
        auto drawPass = [&](const char* activate = nullptr, const char* action = nullptr) {
            if (activate) ImGui::ActivateItemByID(ImGui::FindWindowByName("##pass_fixture")->GetID(activate));
            commands::Begin(action ? action : "");
            ImGui::NewFrame();
            ImGui::SetNextWindowPos({4,4});
            ImGui::SetNextWindowSize({450,700});
            ImGui::Begin("##pass_fixture");
            ImGui::LogToBuffer();
            DrawPassControls();
            const std::string labels = ImGui::GetCurrentContext()->LogBuffer.c_str();
            ImGui::LogFinish();
            ImGui::End();
            ImGui::Render();
            commands::Begin();
            return labels;
        };
        const auto initial = drawPass();
        REQUIRE(initial.find("Next 0.00 m   (0.20 m lower)")!=initial.npos);
        REQUIRE(initial.find("Sampled max cut")==initial.npos);
        REQUIRE(drawPass("Plan settings").find("Sampled max cut 2.20 m")!=std::string::npos);
        REQUIRE(drawPass("Plan settings").find("Sampled max cut")==std::string::npos);
        readout::standard = true;
        REQUIRE(drawPass().find("Next 0.00 ft   (0.66 ft lower)")!=std::string::npos);
        readout::standard = false;
        g_world = false;
        g_detail = kRoadOnly;
        REQUIRE(drawPass().find("Turn on World")!=std::string::npos);
        drawPass("Turn on World");
        REQUIRE(g_world && drawPass().find("Road only hides")!=std::string::npos);
        g_detail = kAlignmentOnly;
        REQUIRE(drawPass().find("Alignment only hides")!=std::string::npos);
        drawPass("Use Focus");
        REQUIRE(g_detail==kFocus);
        g_worldHide.Set(0,true);
        REQUIRE(drawPass().find("R01 is hidden in World")!=std::string::npos);
        drawPass("Show in World");
        REQUIRE(!g_worldHide.Has(0) && g_pass.plan.index==3);

        auto refuse = [&] {
            for (auto action : {"pass previous","pass next","pass finished grade","pass starting offset"}) {
                strcpy_s(g_startOffset,"5");
                drawPass(nullptr,action);
                if (g_pass.plan.index!=3 || g_pass.plan.Last()!=4) return false;
            }
            return true;
        };
        g_follow = true;
        REQUIRE(refuse());
        drawPass(nullptr,"pass clear");
        REQUIRE(g_pass.Ready());
        g_follow = false;
        g_stake = kNoStake;
        REQUIRE(refuse());
        g_stake = 0;
        drawPass(nullptr,"pass starting offset");
        REQUIRE(!g_pass.settingsOpen && g_pass.plan.index==0 && g_pass.plan.Last()==10);
        drawPass("Next pass");
        REQUIRE(g_pass.plan.index==1);
        drawPass("Finished grade");
        REQUIRE(g_pass.plan.index==10);
        drawPass("Previous##pass");
        REQUIRE(g_pass.plan.index==9);
        REQUIRE(g_pass.plan.FromOffset(.5,.501));
        g_pass.plan.Step(1);
        REQUIRE(PassHeight(1)=="+0.001 m");
        g_design.f.push_back({"R02 Spur",false,{{0,0,20,20,1,1},{0,50,20,20,2,2}},1});
        g_design.f.back().elementId=2;
        g_design.f.back().rough=true;
        g_bank.resize(2);
        g_bank[1].feature=1;
        g_bank[1].area=1;
        g_bank[1].rough=true;
        g_bank[1].total=50;
        g_stake=2;
        drawPass(nullptr,"pass next");
        REQUIRE(g_pass.plan.index==1 && g_pass.element==1);
        drawPass(nullptr,"pass scan");
        REQUIRE(g_pass.element==2 && !g_pass.Ready() && !g_pass.settingsOpen);
        g_pass.scan.done=true;
        REQUIRE(g_pass.plan.FromOffset(.5,.7));
        REQUIRE(drawPass().find("Jump to rough grade")!=std::string::npos);
        drawPass("Rough grade");
        REQUIRE(!g_pass.plan.Offset() && drawPass().find("Target at rough grade")!=std::string::npos);
        ++g_geomRev;
        REQUIRE(drawPass().find("Design changed.")!=std::string::npos);
        g_stake = kNoStake;
        drawPass(nullptr,"pass clear");
        REQUIRE(!g_pass.source && !*g_startOffset && !*g_passDepth);
        g_stake = 0;
        g_design.f.pop_back();
        g_bank.clear();
        readout::standard = unitsBefore;
        puts("PASS short last step, folded setup, grid remedies, selection and tracking locks");
    }

    // #66: reveal a pad whose point is snapped to a road point. The pad is
    // drawn first, but the road's already visible ID should stay in place.
    g_pass = {};
    g_detail = kFull;
    g_design.f = {{"Pad", true, {{0,20,0}}, 0}, {"Road", false, {{0,20,0}}, 1}};
    g_design.f[0].elementId = 2;
    g_design.f[1].elementId = 1;
    const auto oldGround = dtg::g_ground;
    dtg::g_ground = [](uintptr_t, float, float) { return 0.f; };
    g_postGround.Clear();
    g_lblPlacer.Reset();
    auto labelTop = [&](bool hidePad, size_t selected) {
        g_worldHide.Set(0, hidePad);
        ImGui::NewFrame();
        auto* dl = ImGui::GetBackgroundDrawList();
        DrawWorldScene(dl,view,1,selected,0);
        // The name is above its point. Read the top of each colour's ink.
        std::array<float,2> top{300,300};
        for (const auto& v : dl->VtxBuffer)
            for (int i = 0; i < 2; ++i)
                if (v.col == mapview::ProjectColour(i)) top[i] = std::min(top[i], v.pos.y);
        ImGui::Render();
        return top;
    };
    const auto road = labelTop(true, SIZE_MAX);
    REQUIRE(road[1] < 280);
    const auto both = labelTop(false, SIZE_MAX);
    REQUIRE(both[1] == road[1] && both[0] < both[1]);
    REQUIRE(labelTop(false, SIZE_MAX) == both);
    const auto pad = labelTop(false, 0);
    REQUIRE(pad[0] == road[1] && pad[1] < pad[0]);
    // With the overlay off, deleting the elevated point moves the other
    // point into its cache slot before the 250 ms refresh.
    const bool worldWasOn = g_world;
    g_world = false;
    g_postGround.Clear();
    g_design.f = {{"Road", false, {{1,20,0,0,1},{0,20,0,0,2}}, 0}};
    dtg::g_ground = [](uintptr_t, float x, float) { return x > .5f ? 10.f : 0.f; };
    UpdateFirstPersonTarget(1, 10, view, true);
    REQUIRE(g_fpTarget.id == 2);
    g_design.f.front().pts.erase(g_design.f.front().pts.begin());
    UpdateFirstPersonTarget(1, 11, view, true);
    REQUIRE(g_fpTarget.id == 2);
    g_fpOpen = true;
    g_design.f.front().pts.front().x = 1;
    UpdateFirstPersonTarget(1, 12, view, true);
    REQUIRE(g_fpTarget.id == 2);
    g_fpOpen = false;
    UpdateFirstPersonTarget(1, 13, view, true);
    REQUIRE(g_fpTarget.area < 0);
    g_fpLastForward = {};
    g_world = worldWasOn;
    dtg::g_ground = oldGround;
    g_postGround.Clear();
    puts("PASS snapped world labels keep their slots on reveal and yield to selection");

    // The straight red stake legs should disappear on the bend. The road
    // view adds the cut/fill ribbon to the same yellow line, with no target.
    g_design.f = {{"RedRoad", false, {{-10,20,0}, {0,20,0}, {0,30,0}}, 0},
                  {"Pad", true, {{-4,20,0}, {4,20,0}, {4,24,0}}, 1}};
    g_align = {align::Build(g_design.f[0], 0, [](const stake::P&) { return 5.; }, 2)};
    g_bank = {bank::Make(g_align[0], 0., 0.)};
    REQUIRE(g_align[0].path.size() > 3 && !g_align[0].rings.empty());
    struct Ink { int yellow = 0, ribbon = 0, other = 0, target = 0, projection = 0, boundary = 0; };
    auto overlay = [&](int mode) {
        g_detail = mode;
        ImGui::NewFrame();
        auto* dl = ImGui::GetBackgroundDrawList();
        const int start = dl->VtxBuffer.Size;
        DrawWorldScene(dl,view,0,0,0);
        Ink ink;
        for (int i = start; i < dl->VtxBuffer.Size; ++i) {
            const auto col = dl->VtxBuffer[i].col;
            if (!(col & IM_COL32_A_MASK)) continue;
            if (col == IM_COL32(166,207,242,18)) ++ink.projection;
            if (col == mapview::CutFillCol(NAN,210)) ++ink.boundary;
            if (col == IM_COL32(255,215,30,235)) ++ink.yellow;
            else if (col == mapview::CutFillCol(NAN,55) || col == mapview::CutFillCol(NAN,235) ||
                     col == IM_COL32(0,0,0,150)) ++ink.ribbon;
            else ++ink.other;
        }
        const int before = dl->VtxBuffer.Size;
        DrawSelectionTarget(view,0,0);
        ink.target = dl->VtxBuffer.Size - before;
        ImGui::Render();
        return ink;
    };
    // The ROUGH tag shows wherever the road's surface or point labels do.
    auto roughInk = [&](int mode, size_t selected) {
        g_detail = mode;
        ImGui::NewFrame();
        auto* dl = ImGui::GetBackgroundDrawList();
        DrawWorldScene(dl,view,0,selected,0);
        int n = 0;
        for (const auto& q : dl->VtxBuffer) n += q.col == mapview::kRoughWorldInk;
        ImGui::Render();
        return n;
    };
    for (int mode : {kFocus,kFull,kStakes,kLines,kAlignmentOnly,kRoadOnly}) {
        g_design.f[0].rough = false;
        REQUIRE(!roughInk(mode,0));
        g_design.f[0].rough = true;
        g_lblPlacer.Reset();
        const int ink = roughInk(mode,0);
        REQUIRE((ink > 0) == (mode != kLines && mode != kAlignmentOnly));
    }
    g_lblPlacer.Reset();
    REQUIRE(!roughInk(kFocus,3)); // another element is selected
    g_design.f[0].rough = false;
    g_lblPlacer.Reset();
    puts("PASS World names a Rough road once and leaves Finished roads plain");
    for (bool project : {false,true}) {
        g_independent = project;
        g_design.f[0].elementId = project ? 1 : 0;
        const auto line = overlay(kAlignmentOnly);
        REQUIRE(line.yellow && !line.ribbon && !line.other && !line.target);
        const auto surface = overlay(kRoadOnly);
        REQUIRE(surface.yellow == line.yellow && surface.ribbon && !surface.other && !surface.target);
        const auto savedGrid=g_eg.Result();
        eg::Grid hillside{-30,0,1,61,61};
        for (int z=0;z<=60;++z) for (int x=0;x<=60;++x)
            hillside.y.push_back(z<20 ? 2.f : -2.f);
        REQUIRE(g_eg.Set(hillside));
        g_worldSideSlopes=true;
        const auto original=SlopeSettings();
        g_cutSlope=g_fillSlope=2;
        g_slopeReach=2;
        auto flat=hillside;
        std::fill(flat.y.begin(),flat.y.end(),2.f);
        REQUIRE(g_eg.Set(flat));
        const auto shortReach=overlay(kRoadOnly);
        REQUIRE(shortReach.boundary>0 && !shortReach.projection);
        g_slopeReach=15;
        REQUIRE(g_eg.Set(hillside));
        const auto slopes=overlay(kRoadOnly);
        REQUIRE(slopes.yellow==surface.yellow && slopes.ribbon==surface.ribbon && slopes.other>0);
        // This fixture has no live ground. The contact line must use the
        // same unknown color as the face, even on a surveyed cut or fill.
        REQUIRE(slopes.projection>0);
        REQUIRE(slopes.boundary>0);
        REQUIRE(!overlay(kAlignmentOnly).other);
        g_worldSideSlopes=false;
        const auto without=overlay(kRoadOnly);
        REQUIRE(without.yellow==surface.yellow && without.ribbon==surface.ribbon && !without.other);
        g_cutSlope=original.cut; g_fillSlope=original.fill; g_slopeReach=original.reach;
        g_worldSideSlopes=true;
        g_worldHide.Set(0,true);
        const auto hidden = overlay(kRoadOnly);
        REQUIRE(g_eg.Set(savedGrid));
        REQUIRE(!hidden.yellow && !hidden.ribbon && !hidden.other && !hidden.target);
        g_worldHide.Set(0,false);
    }
    g_independent = false;
    g_align.clear(); g_bank.clear();
    g_design.f[0].pts.resize(2);
    const auto straight = overlay(kRoadOnly);
    REQUIRE(straight.yellow && straight.ribbon && !straight.other && !straight.target);
    puts("PASS alignment and road views on a curve and a two-stake road");

    // DT-0521: pad outlines. The real scene builds, with the depth test on and off.
    {
        const auto heldGround = dtg::g_ground;
        const bool heldFollow = g_follow;
        g_independent = true; g_pass = {};
        dtg::g_ground = [](uintptr_t, float x, float z) {
            // High around the outline, with a strip at grade and a low strip inside.
            if (z>21 && z<27 && std::abs(x)<3) return x<0 ? -4.f : -5.f;
            return 22.f;
        };
        stake::Feature a{"A", true, {{-4,20,-4,1,1},{4,20,-4,2,2},{4,28,-4,3,3},{-4,28,-4,4,4}}, 0}, b = a;
        a.elementId = 1; b.elementId = 2; b.area = 1;
        for (auto& q : b.pts) q.x += 12;
        stake::ShapePad(a); stake::ShapePad(b);
        REQUIRE(a.tri.size() == 2 && b.tri.size() == 2);
        g_design.f = {a, b};
        const auto before = g_design.f;
        uintptr_t scene = 1;
        std::vector<ImVec2> pixels; std::vector<double> reach;            // the last scene: where each vertex is, and how far
        struct Edge { int core[2]{}, casing = 0, ticks = 0, cut = 0, fill = 0, grade = 0; double low = 1e9; };
        auto pads = [&](int mode, size_t selected, bool depth) {
            g_detail = mode; g_postGround.Clear();
            ImGui::NewFrame();
            Edge out;
            {
                worlddepth::Builder builder(view.e, 0, io.DisplaySize);
                g_worldDepthBuild = depth ? &builder : nullptr;
                DrawWorldScene(&builder.list, view, scene, selected, 0);
                g_worldDepthBuild = nullptr;
                const auto& vtx = builder.list.VtxBuffer;
                pixels.clear(); reach.clear();
                for (int i = 0; i < vtx.Size; ++i) pixels.push_back(vtx[i].pos);
                for (const auto& t : builder.tagged) reach.push_back(std::hypot(t.xyz[0], t.xyz[1], t.xyz[2]));
                for (int i = 0; i < vtx.Size; ++i) {
                    const ImU32 rgb = vtx[i].col & ~IM_COL32_A_MASK;
                    for (int f = 0; f < 2; ++f) out.core[f] += rgb == (mapview::ProjectColour(f) & ~IM_COL32_A_MASK);
                    out.ticks += vtx[i].col == kPadTracked;
                    out.cut += vtx[i].col == mapview::CutFillCol(1,55);
                    out.fill += vtx[i].col == mapview::CutFillCol(-1,55);
                    out.grade += vtx[i].col == mapview::CutFillCol(0,55);
                    if (vtx[i].col != kPadSelected) continue;
                    ++out.casing;
                    if (depth && size_t(i) < builder.tagged.size())
                        out.low = std::min(out.low, double(builder.tagged[i].xyz[1]) + view.e[1]);
                }
            }
            ImGui::Render();
            return out;
        };
        const auto low = pads(kFocus, 0, true);
        // Only the selected pad has the casing. With depth on, all of it lies above the ground left to cut.
        REQUIRE(low.casing && low.core[0] && low.core[1] && !low.ticks);
        REQUIRE(low.cut && low.fill && low.grade);
        const auto seeThrough = pads(kFull, SIZE_MAX, false);
        REQUIRE(seeThrough.cut && seeThrough.fill && seeThrough.grade);
        // Focus shades pads that are not selected too. Lines and points only never do.
        for (const size_t selected : {SIZE_MAX, size_t(4)}) {
            const auto focus = pads(kFocus, selected, true);
            REQUIRE(focus.cut && focus.fill && focus.grade);
        }
        REQUIRE(!pads(kLines, 0, true).cut && !pads(kStakes, 0, true).cut);
        REQUIRE(std::fabs(low.low - (22 + cutfill::kDrapeLift)) < 1e-4);
        REQUIRE(pads(kFocus, 0, false).casing && !pads(kFocus, SIZE_MAX, true).casing);
        for (int mode : {kFull, kStakes, kLines}) REQUIRE(pads(mode, 4, true).casing);
        for (int mode : {kAlignmentOnly, kRoadOnly}) {
            const auto none = pads(mode, 0, true);
            REQUIRE(!none.casing && !none.core[0] && !none.core[1]);
        }
        // Grass over the pad: every vertex stays on its pixel. The pad's come nearer, by no more than the reach.
        {
            pads(kFull, 0, true);
            const auto bare = pixels; const auto far0 = reach;
            const auto heldGrass = g_grass;
            // The scene caches grass for two seconds, so use another site number to read it again.
            g_grass = [](uintptr_t, float, float) { return true; };
            scene = 2;
            const auto grown = pads(kFull, 0, true);
            REQUIRE(grown.cut && grown.fill && grown.grade && grown.casing);
            REQUIRE(pixels.size() == bare.size() && reach.size() == far0.size() && !reach.empty());
            int nearer = 0;
            for (size_t i = 0; i < reach.size(); ++i) {
                REQUIRE(std::hypot(pixels[i].x - bare[i].x, pixels[i].y - bare[i].y) < 0.1f);
                REQUIRE(reach[i] <= far0[i] + 1e-3 && far0[i] - reach[i] <= padline::kGrassReach + 1e-3);
                nearer += far0[i] - reach[i] > 0.1;
            }
            REQUIRE(nearer > 100);
            pads(kFull, 0, false);                                        // see-through never asks
            g_grass = heldGrass; scene = 1;
        }
        // Ticks follow the armed pad by identity, even when the other one is selected.
        trial::Run run{1, 1, {}};
        run.project = true;
        run.directPad = std::make_shared<trial::PadSurface>(0, b);        // stale index: the element is what counts
        auto session = std::make_shared<contour::Session>(std::make_shared<const trial::Run>(run), contour::Driver::Guidance, 1);
        contour::active = session; g_follow = true;
        REQUIRE(!TrackedPad(g_design.f[0]) && TrackedPad(g_design.f[1]));
        const auto tracked = pads(kFocus, 0, true);
        REQUIRE(tracked.ticks && tracked.casing && pads(kFocus, 0, false).ticks);
        g_worldHide.Set(1, true);                                         // hidden stays hidden, tracked or not
        const auto hidden = pads(kFocus, 0, true);
        REQUIRE(!hidden.ticks && !hidden.core[1] && hidden.casing);
        g_worldHide.Set(1, false); g_worldHide.Set(0, true);
        REQUIRE(!pads(kFocus, 0, true).casing);
        g_worldHide.Set(0, false);
        session->Cancel(contour::Stop::Seat);
        REQUIRE(!pads(kFocus, 0, true).ticks);
        contour::active = std::shared_ptr<contour::Session>{};
        g_follow = heldFollow;
        for (size_t f = 0; f < before.size(); ++f) for (size_t i = 0; i < before[f].pts.size(); ++i) {
            const auto &p = before[f].pts[i], &q = g_design.f[f].pts[i];
            REQUIRE(p.x == q.x && p.y == q.y && p.z == q.z && before[f].tri == g_design.f[f].tri);
        }
        // DT-0563: side slopes round the pads, through the real scene, switch and cache.
        {
            const auto savedGrid = g_eg.Result();
            const auto settings = SlopeSettings();
            const bool heldWorld = g_worldSideSlopes;
            const int heldEgOn = g_egOn;
            g_egOn = false; g_cutSlope = g_fillSlope = 2; g_slopeReach = 15; g_worldSideSlopes = true;
            dtg::g_ground = [](uintptr_t, float, float) { return -1.f; };
            auto survey = [](float y) {
                eg::Grid grid{-60,-40,1,121,121};
                grid.y.assign(grid.nx * grid.nz, y);
                return g_eg.Set(grid);
            };
            REQUIRE(survey(-1));                                          // 3 m of cut at 2:1
            g_proj = {}; ++g_geomRev; ++g_egRev; scene = 11;
            struct Slopes { int cut = 0, fill = 0, other = 0, line = 0, dash = 0, road = 0; double low = 1e9, left = 1e9; };
            auto slopes = [&](int mode, size_t selected, bool depth, double offset = 0) {
                g_detail = mode; g_postGround.Clear();
                ImGui::NewFrame();
                Slopes out;
                {
                    worlddepth::Builder builder(view.e, 0, io.DisplaySize);
                    g_worldDepthBuild = depth ? &builder : nullptr;
                    DrawWorldScene(&builder.list, view, scene, selected, offset);
                    g_worldDepthBuild = nullptr;
                    const auto& vtx = builder.list.VtxBuffer;
                    for (int i = 0; i < vtx.Size; ++i) {
                        const ImU32 c = vtx[i].col, alpha = c >> IM_COL32_A_SHIFT;
                        out.dash += c == IM_COL32(166,207,242,18);
                        out.line += alpha == 210;
                        out.road += alpha == 55;
                        if (alpha != 43) continue;
                        ++(c == mapview::CutFillCol(3,43) ? out.cut : c == mapview::CutFillCol(-3,43) ? out.fill : out.other);
                        if (!depth || size_t(i) >= builder.tagged.size()) continue;
                        out.low = std::min(out.low, double(builder.tagged[i].xyz[1]) + view.e[1]);
                        out.left = std::min(out.left, double(builder.tagged[i].xyz[0]) + view.e[0]);
                    }
                }
                ImGui::Render();
                return out;
            };
            const auto all = slopes(kFull, SIZE_MAX, false), one = slopes(kFocus, 0, false);
            REQUIRE(all.cut && all.line && all.dash && !all.fill);
            REQUIRE(one.cut && one.line && one.cut < all.cut);            // focus: this pad's
            REQUIRE(!slopes(kFocus, SIZE_MAX, false).cut);
            for (int mode : {kStakes, kLines, kAlignmentOnly, kRoadOnly}) REQUIRE(!slopes(mode, 0, false).cut);
            // Depth view lays them on the dirt left to cut and leaves out the dashes. A 2 m slope reach is a short face.
            const auto laid = slopes(kFocus, 0, true);
            REQUIRE(laid.cut && !laid.dash && std::fabs(laid.low - (-1 + cutfill::kDrapeLift)) < 1e-3);
            REQUIRE(std::fabs(laid.left - -10) < .01);
            g_slopeReach = 2;
            REQUIRE(std::fabs(slopes(kFocus, 0, true).left - -6) < .01);
            g_slopeReach = 15;
            // The switch hides just the faces. A zero ratio removes that side.
            g_worldSideSlopes = false;
            const auto off = slopes(kFull, SIZE_MAX, false);
            REQUIRE(!off.cut && !off.line && !off.dash && off.road == all.road);
            g_worldSideSlopes = true;
            REQUIRE(slopes(kFull, SIZE_MAX, false).cut == all.cut);
            g_cutSlope = 0; REQUIRE(!slopes(kFull, SIZE_MAX, false).cut); g_cutSlope = 2;
            // Hidden elements stay hidden. The neighbour still owns its own ground.
            g_worldHide.Set(0, true);
            const auto second = slopes(kFull, SIZE_MAX, false);
            REQUIRE(second.cut && second.cut < all.cut);
            g_worldHide.Set(0, false);
            // A dug face turns to fill colours while its shape still follows the original survey.
            dtg::g_ground = [](uintptr_t, float, float) { return -10.f; }; scene = 12;
            const auto dug = slopes(kFull, SIZE_MAX, false);
            REQUIRE(dug.fill == all.cut + all.other && !dug.cut);      // lighter shades near the contact before
            // A new survey or a moved pad is picked up at once. A capture under way shows nothing yet.
            REQUIRE(survey(-4)); ++g_egRev;
            REQUIRE(!slopes(kFull, SIZE_MAX, false).fill);
            for (auto& q : g_design.f[0].pts) q.y += 2;
            ++g_geomRev;
            const auto moved = slopes(kFull, SIZE_MAX, false);
            REQUIRE(moved.fill && moved.fill < dug.fill);
            g_egOn = true; REQUIRE(!slopes(kFull, SIZE_MAX, false).fill); g_egOn = false;
            REQUIRE(slopes(kFull, SIZE_MAX, false).fill == moved.fill);
            g_design.f = before; ++g_geomRev;
            // A real joined road through the projection: no pad face crosses it.
            {
                const auto heldProject = g_editor.project;
                g_proj.d = g_design; g_proj.d.f.push_back({"Road", false, {{0,24,-4,9,9},{0,60,-4,10,10}}, 2});
                g_design.f.push_back(g_proj.d.f.back());
                REQUIRE(survey(-1)); ++g_egRev; ++g_geomRev;
                const double half = DefaultWidth(g_design.f[2]) * .5;
                int beside = 0;
                for (const auto& f : PadSlopes(scene, 0)) for (const auto* s : {&f.from, &f.to}) if (s->dz > .9) {
                    REQUIRE(std::abs(s->start.x) >= half - .01);
                    ++beside;
                }
                REQUIRE(beside);
                g_design.f = before; g_proj = {}; ++g_geomRev; g_editor.project = heldProject;
            }
            // The faces as drawn, road and pad apart: each in Focus with the other one not selected.
            {
                using Quad = std::array<stake::P, 4>;
                const auto heldAlign = g_align; const auto heldBank = g_bank;
                auto drawn = [&](int mode, size_t selected, bool depth, int* inks) {
                    g_detail = mode; g_postGround.Clear();
                    ImGui::NewFrame();
                    std::vector<Quad> out;
                    *inks = 0;
                    {
                        worlddepth::Builder builder(view.e, 0, io.DisplaySize);
                        g_worldDepthBuild = depth ? &builder : nullptr;
                        DrawWorldScene(&builder.list, view, scene, selected, 0);
                        g_worldDepthBuild = nullptr;
                        const auto& vtx = builder.list.VtxBuffer;
                        for (int i = 0; i + 3 < vtx.Size; ++i) {
                            if (vtx[i].col >> IM_COL32_A_SHIFT != 43) continue;
                            if (depth && size_t(i) + 3 < builder.tagged.size()) {
                                Quad q;
                                for (int j = 0; j < 4; ++j) {
                                    const auto& at = builder.tagged[i + j].xyz;
                                    q[j] = {at[0] + view.e[0], at[2] + view.e[2], at[1] + view.e[1]};
                                }
                                out.push_back(q);
                            }
                            ++*inks; i += 3;
                        }
                    }
                    ImGui::Render();
                    return out;
                };
                auto over = [](const std::vector<Quad>& faces, double x, double z) {
                    double y;
                    for (const auto& q : faces)
                        if (stake::InTri(q[0], q[1], q[2], x, z, &y) || stake::InTri(q[0], q[2], q[3], x, z, &y)) return true;
                    return false;
                };
                dtg::g_ground = [](uintptr_t, float, float) { return -1.f; };
                REQUIRE(survey(-1)); ++g_egRev;
                stake::Feature pad{"Pad", true, {{-10,20,-4,1,1},{10,20,-4,2,2},{10,30,-4,3,3},{-10,30,-4,4,4}}, 0};
                pad.elementId = 1; stake::ShapePad(pad);
                struct Case { const char* name; std::vector<stake::P> road; bool joined; };
                for (const auto& c : {Case{"straight", {{0,25,-4,9,9},{0,60,-4,10,10}}, false},
                                      Case{"oblique", {{0,25,-4,9,9},{25,60,-4,10,10}}, false},
                                      Case{"joined curve", {{0,25,-4,9,9},{0,38,-4,10,10},{16,56,-4,11,11}}, true}}) {
                    g_design.f = {pad, {"Road", false, c.road, 1}};
                    g_design.f[1].elementId = 2;
                    g_align.clear(); g_bank.clear(); g_proj = {};
                    if (c.joined) {
                        g_align = {align::Build(g_design.f[1], 1, [](const stake::P&) { return 15.; }, 2)};
                        g_bank = {bank::Make(g_align[0], 0., 0.)};
                        g_proj = proj::Build(g_design, g_bank, 1);
                        auto join = std::make_shared<junction::PadTransition>();
                        std::string why;
                        REQUIRE(junction::BuildPad({g_bank[0], g_roadWidth}, pad, {false, 0, .3}, join.get(), &why));
                        proj::Attach(g_proj, join);
                    }
                    ++g_geomRev; ++scene;
                    int padInk, roadInk, bothInk, flat;
                    const auto fromPad = drawn(kFocus, 0, true, &padInk), fromRoad = drawn(kFocus, 4, true, &roadInk);
                    const auto both = drawn(kFull, SIZE_MAX, true, &bothInk);
                    REQUIRE(!fromPad.empty() && !fromRoad.empty() && both.size() == fromPad.size() + fromRoad.size());
                    // See-thru draws the same faces.
                    drawn(kFocus, 0, false, &flat); REQUIRE(flat == padInk);
                    drawn(kFocus, 4, false, &flat); REQUIRE(flat == roadInk);
                    int shared = 0, bare = 0, road = 0;
                    for (double x = -12; x < 14; x += .1) for (double z = 20.03; z < 40; z += .1) {
                        const bool a = over(fromPad, x, z), b = over(fromRoad, x, z);
                        shared += a && b; road += b;
                        double y;
                        REQUIRE(!b || !stake::PadTop(pad, x, z, &y));         // no road face across the pad's top
                        // Beside the straight road the two meet: nothing is left uncovered either.
                        bare += !strcmp(c.name, "straight") && std::abs(x) > 3.05 && std::abs(x) < 8.9 && z > 30.05 && z < 35.9 && !a && !b;
                    }
                    printf("INFO %s road at a pad: %.2f m2 under two faces\n", c.name, shared * .01);
                    REQUIRE(road > 1000 && shared < 30);
                    if (!strcmp(c.name, "straight")) {
                        printf("INFO straight road beside the pad: %.2f m2 bare\n", bare * .01);
                        REQUIRE(bare < 30);
                    }
                }
                // A road that ends 1 m short of the far edge leaves that edge's face whole.
                g_align.clear(); g_bank.clear(); g_proj = {};
                g_design.f = {pad, {"Road", false, {{0,60,-4,9,9},{0,21,-4,10,10}}, 1}};
                ++g_geomRev; ++scene;
                int ink;
                const auto front = drawn(kFocus, 0, true, &ink);
                for (double x = -9.5; x < 10; x += .5) REQUIRE(over(front, x, 19.5) && over(front, x, 15));
                g_align = heldAlign; g_bank = heldBank; g_proj = {};
                g_design.f = before; ++g_geomRev;
                puts("PASS overlap stays within tolerance and the far pad edge keeps its slope");
            }
            // Every pad's slopes at once. The faces are kept between frames.
            g_design.f.clear();
            for (int i = 0; i < 40; ++i) {
                stake::Feature f{"P", true, {}, i};
                const double x = (i % 8 - 4) * 30, z = 20 + i / 8 * 30;
                f.pts = {{x,z,-4,1,1},{x+20,z,-4,2,2},{x+20,z+20,-4,3,3},{x,z+20,-4,4,4}};
                f.elementId = i + 1;
                stake::ShapePad(f);
                g_design.f.push_back(f);
            }
            eg::Grid grid{-200,-100,1,401,401};
            grid.y.assign(grid.nx * grid.nz, 0.f);
            dtg::g_ground = [](uintptr_t, float, float) { return 0.f; };
            REQUIRE(g_eg.Set(grid)); ++g_egRev; ++g_geomRev; scene = 13;
            for (const bool depth : {false, true}) {
                double cost[2];
                for (const bool on : {false, true}) {
                    g_worldSideSlopes = on;
                    slopes(kFull, SIZE_MAX, depth);
                    const auto t0 = std::chrono::steady_clock::now();
                    for (int i = 0; i < 30; ++i) slopes(kFull, SIZE_MAX, depth);
                    cost[on] = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 30;
                }
                printf("INFO 40 pads in %s: %.3f ms a frame, %.3f ms with side slopes\n", depth ? "depth" : "see-thru", cost[0], cost[1]);
            }
            g_design.f = before;
            g_cutSlope = settings.cut; g_fillSlope = settings.fill; g_slopeReach = settings.reach;
            g_worldSideSlopes = heldWorld; g_egOn = heldEgOn;
            if (savedGrid.Valid()) { REQUIRE(g_eg.Set(savedGrid)); } else g_eg.Clear();
            ++g_egRev; ++g_geomRev;
            puts("PASS pad side slopes follow the switch, detail, depth, survey and design");
        }
        // Cost of a busy site: 40 pads of 60 x 60 m around the eye, ground cache warm.
        g_design.f.clear();
        for (int i = 0; i < 40; ++i) {
            stake::Feature f{"P", true, {}, i};
            const double x = (i % 8 - 4) * 70, z = 20 + i / 8 * 70;
            f.pts = {{x,z,-4,1,1},{x+60,z,-4,2,2},{x+60,z+60,-4,3,3},{x,z+60,-4,4,4}};
            f.elementId = i + 1;
            stake::ShapePad(f);
            g_design.f.push_back(f);
        }
        pads(kFocus, 0, true);
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 100; ++i) pads(kFocus, 0, true);
        printf("INFO 40 pads, whole scene with depth: %.3f ms a frame\n",
               std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 100);
        for (const bool grown : {false, true}) {                          // every pad shaded, bare and then in grass
            const auto held = g_grass;
            if (grown) g_grass = [](uintptr_t, float, float) { return true; };
            scene = grown ? 4 : 3;
            pads(kFull, 0, true);
            const auto t1 = std::chrono::steady_clock::now();
            for (int i = 0; i < 40; ++i) pads(kFull, 0, true);
            printf("INFO 40 shaded pads %s: %.3f ms a frame\n", grown ? "in grass" : "on bare ground",
                   std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count() / 40);
            g_grass = held;
        }
        g_design.f.clear();
        g_independent = false; dtg::g_ground = heldGround; g_postGround.Clear();
    }
    puts("PASS pad outlines: selected, tracked, hidden, detail modes and ground left to cut");
    ImGui::DestroyContext();
    puts("Survey slip volumes and key card passed");
    return 0;
}
