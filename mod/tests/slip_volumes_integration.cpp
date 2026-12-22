// Headless integration fixture for the real survey slip, with synthetic terrain and no game.
// Compile with the same SDK flags and Dear ImGui objects as playtest_integration.cpp.
#include "../src/survey_design.cpp"

#define REQUIRE(expr) do { if (!(expr)) { printf("FAIL %d: %s\n", __LINE__, #expr); return 1; } } while (0)

static void IgnoreLog(const char*, const char*, ...) {}

int main() {
    static int pressed = 0;
    static int volumeKeyReads = 0;
    static std::vector<std::string> reads;
    static std::string preset = "3 button", units, volume, languageCode, limiterSetting="hard";
    MLApi api{};
    api.Setting = [](const char*, const char* name, char* out, int n) {
        if (!strcmp(name, "readout units")) snprintf(out, n, "%s", units.c_str());
        else if (!strcmp(name, "language")) snprintf(out, n, "%s", languageCode.c_str());
        else if (!strcmp(name, "volume units")) snprintf(out, n, "%s", volume.c_str());
        else if (!strcmp(name, "radial mouse")) snprintf(out, n, "%s", preset.c_str());
        else return 0;
        return 1;
    };
    api.SetSetting = [](const char*, const char* name, const char* value) {
        if (!strcmp(name, "readout units")) units = value;
        else if (!strcmp(name, "language")) languageCode = value;
        else if (!strcmp(name, "volume units")) volume = value;
        else if (!strcmp(name, "excavator limiter")) limiterSetting = value;
        else return 0;
        return 1;
    };
    api.KeyPressed = [](const char*, const char* name) {
        return std::strcmp(name, "volumes") == 0 ? std::exchange(pressed, 0) : 0;
    };
    api.KeyName = [](const char*, const char* name, char* out, int size) {
        reads.push_back(name);
        if (std::strcmp(name, "volumes") == 0) {
            volumeKeyReads++;
            snprintf(out, size, "Alt+V");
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
        api.KeyPressed = [](const char*, const char* name) {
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
        Hud slip;
        slip.on = false;
        HandleSlipKeys(true,true,slip.on,slip.mode);
        REQUIRE(!slip.on && !cycle && !toggle && !card && !g_keysCard && slip.mode == SlipMode::Full);
        for (auto next : {SlipMode::Lite, SlipMode::Minimap, SlipMode::Full}) {
            cycle = toggle = true;  // loader may report both edges with Shift down
            HandleSlipKeys(true,false,slip.on,slip.mode);
            REQUIRE(slip.on && slip.mode == next && !g_keysCard && !cycle && !toggle && !card);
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
        g_keysCard = false;
        api = previous;
        puts("PASS slip cycle, key card, hidden HUD, text entry and tracking overrides");
    }
    // Flower Hill #26. Only the stock carrier with its own mounted digging
    // bucket qualifies. Names alone, loose tools and other carriers do not.
    {
        using contour::Driver;
        using contour::Mode;
        std::vector<uintptr_t> site(0x11bf0/8+1), carrier(0x1060/8+1), tool(0x1050/8+1);
        uintptr_t attachment=uintptr_t(tool.data());
        g_machine=uintptr_t(carrier.data());
        g_site=uintptr_t(site.data());
        site[0x11be8/8]=uintptr_t(&attachment);
        site.back()=1;
        tool.back()=g_machine;
        carrier.back()=attachment+0x1058;
        static const char* name="delivered_excavator_bucket";
        api.MachineName=[](uintptr_t,char* out,int n) { return snprintf(out,n,"%s",name); };
        uintptr_t mount=0;
        auto profile=[&]{return TrackingProfile(Driver::Excavator,"excavator_2",1.397f,&mount);};
        REQUIRE(profile().mode==Mode::Limit && mount==attachment);
        REQUIRE(TrackingProfile(Driver::Guidance,"excavator_2",1.397f).mode==Mode::Guidance);
        REQUIRE(TrackingProfile(Driver::Excavator,"loader_2",1.397f).mode==Mode::Guidance);
        name="delivered_planing_bucket";
        REQUIRE(profile().mode==Mode::Guidance);
        name="excavator_bucket";
        REQUIRE(profile().mode==Mode::Limit);
        carrier.back()=0;
        REQUIRE(profile().mode==Mode::Guidance);
        carrier.back()=attachment+0x1058;
        tool.back()=0;
        REQUIRE(profile().mode==Mode::Guidance);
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
                DrawSurveySlip(0, slip);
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
    change.name = "language"; change.value = "zh-cn";
    MapEdit(change); ReadLanguage();
    REQUIRE(languageCode == "zh-CN" && SettingsSnapshot().language == "zh-CN");
    {
        using namespace l10n;
        const Message labels[] = {SlipLite, SlipFull, SlipSurvey, SlipEast, SlipNorth, SlipGround, SlipPosition, SlipHeading, SlipMove,
            SlipElement, SlipStakeout, SlipPoint, SlipStake, SlipNone, SlipBearing, SlipDesign, SlipPointEast, SlipPointNorth,
            SlipMapKeys, SlipUnbound, SlipNumLock, SlipMouse, SlipSource, SlipMultiplayer, SlipProject, SlipSaved,
            SlipNewProject, SlipUnlinked, SlipAwaiting, SlipCountdown, SlipSetHeight, SlipTypeHint, SlipCross, SlipLevel,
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
        REQUIRE(SlipMouse.text[0] == settings_spec::MouseHintText());
        REQUIRE(SlipProjectText("Autosave in 1:09").text == "Autosave in 1:09");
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
            REQUIRE(SlipProjectText("Autosave in 1:09").text == t(SlipCountdown, {"1:09"}));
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
        }
    }
    change.value = "unknown"; MapEdit(change);
    REQUIRE(languageCode == "zh-CN" && DesignSig() == beforeUnits);
    languageCode = "unsupported"; ReadLanguage();
    REQUIRE(SettingsSnapshot().language == "en" && !readout::standard);
    REQUIRE(!strcmp(l10n::Resolve(l10n::SlipDesign, nullptr).text, "DESIGN") && DesignSig() == beforeUnits);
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
    REQUIRE(KeyCardBinding("volumes",nullptr,true)=="Shift+Alt+V");
    REQUIRE(KeyCardBinding("undo edit",nullptr,false)=="F11" && KeyCardBinding("redo edit",nullptr,false)=="F12");
    REQUIRE(KeyCardBinding("select target alternate",nullptr,false)=="F3");
    REQUIRE(KeyCardBinding(nullptr,"Right mouse",false)=="Right mouse");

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
        REQUIRE(!strcmp(g_hud.msg, project ? "World: focus on the selected element" : "World: focus on the selected colour"));
        REQUIRE(!strcmp(WorldDetailName(true), "focus"));
    }
    // Both key references use the same source rules. Capture the names the
    // actual HUD requests from the loader, including each on-foot preset.
    for (bool project : {false,true}) for (const char* mouse : {"3 button", "5 button", "right mouse"}) {
        preset = mouse; g_independent = project; io.DisplaySize = ImVec2(2560,1440);
        reads.clear(); ImGui::NewFrame(); ImGui::LogToBuffer(); KeysCard(310,55);
        const std::string labels = ImGui::GetCurrentContext()->LogBuffer.c_str();
        ImGui::LogFinish(); ImGui::Render();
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
        REQUIRE(labels.find("S&D (SOLO)") < labels.find("ROAD CURVES"));
        REQUIRE(labels.find("ROAD CURVES") < labels.find("RADIAL ON FOOT"));
        REQUIRE((labels.find("SHARE & MP") != std::string::npos) == !project);
    }
    g_independent = false;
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

    // #66: reveal a pad whose point is snapped to a road point. The pad is
    // drawn first, but the road's already visible ID should stay in place.
    g_pass = {};
    g_detail = kFull;
    g_design.f = {{"Pad", true, {{0,20,0}}, 0}, {"Road", false, {{0,20,0}}, 1}};
    g_design.f[0].elementId = 2;
    g_design.f[1].elementId = 1;
    g_postGround.assign(2, 0);
    g_lblPlacer.Reset();
    auto labelTop = [&](bool hidePad, size_t selected) {
        g_worldHide.Set(0, hidePad);
        ImGui::NewFrame();
        auto* dl = ImGui::GetBackgroundDrawList();
        DrawWorldScene(dl,view,g_site,selected,0);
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
    puts("PASS snapped world labels keep their slots on reveal and yield to selection");
    ImGui::DestroyContext();
    puts("Survey slip volumes and key card passed");
    return 0;
}
