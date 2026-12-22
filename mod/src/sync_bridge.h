// Included inside coop. Network() is advanced by the session controller. Only
// the frame thread touches its buffers, and workers hold immutable copies.
#pragma once
static void QueueSurvey(saveio::Job job) {
    if (io.Push(std::move(job))) StartIoWorker(io);
}

// Snapshot the grid incrementally. A changed ground generation discards the
// partial copy. A road edit alone does not invalidate an original-ground grid.
static void PrepareSurvey(Session& s) {
    auto& a=s.automatic;
    if (a.groundRev!=g_egRev || !LocalSurvey()) {
        a.groundRev=g_egRev;
        a.triedSurvey=false;
        a.copying.reset();
        a.worker.reset();
        a.ground=0;
        a.survey.reset();
    }
    if (io.Busy()) return;
    if (a.worker) {
        auto done=std::move(a.worker);
        a.survey=std::move(done->attachment);
        if (a.survey) a.ground=done->ground;
    }
    if (!LocalSurvey() || a.triedSurvey || !Network().connected || !a.design) return;
    const auto& live=g_eg.Result();
    if (!a.copying) {
        a.copying=std::make_shared<eg::Grid>();
        auto& copy=*a.copying;
        copy.nx=live.nx; copy.nz=live.nz;
        copy.x0=live.x0; copy.z0=live.z0; copy.cell=live.cell;
        copy.y.reserve(live.y.size());
    }
    auto& samples=a.copying->y;
    const size_t end=std::min(live.y.size(),samples.size()+256*1024);
    samples.insert(samples.end(),live.y.begin()+samples.size(),live.y.begin()+end);
    if (end!=live.y.size()) return;
    a.triedSurvey=true;
    auto work=a.worker=std::make_shared<SurveyWork>();
    work->grid=std::move(a.copying);
    saveio::Job job;
    job.kind=saveio::Kind::Task;
    job.run=[work,design=a.design](string*) {
        Snapshot snap;
        if (Decode(*design,snap) && (snap.ground=GroundId(*work->grid))) {
            auto bytes=std::make_shared<string>(Attachment(snap,work->grid.get()));
            if (!bytes->empty()) {
                work->ground=snap.ground;
                work->attachment=std::move(bytes);
            }
        }
        return true;
    };
    QueueSurvey(std::move(job));
}

static void PausePublication(Session& s) {
    auto& a=s.automatic;
    a.design.reset();
    Network().Publish({},a.survey,AutoRules());
    s.note="Waiting for stakes";
}

static void PublishDesign(Session& s) {
    auto& a=s.automatic;
    const auto now=GetTickCount64();
    const auto stamp=Inputs(s.layout.signature);
    if (a.latest!=stamp) {
        a.latest=stamp;
        a.due=s.revision ? now+150 : now;
        a.design.reset();
    }
    PrepareSurvey(s);
    if ((!a.design || s.host.ground!=a.ground) && now>=a.due) {
        Snapshot snap=Current(s.layout);
        snap.code=s.code;
        snap.site=Digest(s.site);
        snap.revision=s.revision+1;
        snap.ground=a.ground;
        auto bytes=std::make_shared<string>(Encode(snap));
        Snapshot check;
        if (!Decode(*bytes,check) || !check.view.Matches(s.layout)) {
            PausePublication(s);
            s.note="Unsupported design";
            a.due=now+2000;
            return;
        }
        a.design=std::move(bytes);
        s.revision=snap.revision;
        s.host=Describe(snap);
        s.inputCode=s.host.Code();
        s.published=stamp;
    }
    Network().Publish(a.design,a.survey,AutoRules());
    if (!a.design) s.note="Updating design";
    else if (!Network().connected) s.note="Waiting for S&D guests";
    else if (stamp.hasSurvey && !a.survey)
        s.note=a.triedSurvey && !a.worker ? "Survey unavailable" : "Sharing design. Preparing survey";
    else s.note="Sharing host design";
}

static void ReceiveSurvey(Session& s) {
    auto& a=s.automatic;
    const auto& bytes=Network().survey;
    if (a.survey!=bytes) {
        a.survey=bytes;
        a.worker.reset();
        a.triedSurvey=false;
        s.grid.reset();
    }
    if (!s.host.ground || !bytes || io.Busy()) return;
    if (a.worker) {
        auto done=std::move(a.worker);
        if (done->ground==s.host.ground) s.grid=std::move(done->grid);
    }
    if (a.triedSurvey) return;
    a.triedSurvey=true;
    auto work=a.worker=std::make_shared<SurveyWork>();
    saveio::Job job;
    job.kind=saveio::Kind::Task;
    // The same survey can accompany many successive designs. Only the host's
    // site, session and checked grid ID must match the current design.
    job.run=[work,bytes,site=s.accepted->site,code=s.code,ground=s.host.ground](string*) {
        Snapshot snap;
        auto grid=std::make_shared<eg::Grid>();
        if (ReadAttachment(*bytes,snap,*grid) && snap.site==site && snap.code==code && snap.ground==ground) {
            work->grid=std::move(grid);
            work->ground=ground;
        }
        return true;
    };
    QueueSurvey(std::move(job));
}

static bool ReceiveDesign(Session& s) {
    auto& a=s.automatic;
    auto& net=Network();
    // The wire layer binds all revisions to the current host, lobby and
    // handshake. A null pointer means the old view is no longer current.
    const bool changed=a.design!=net.design;
    if (changed || !net.design) {
        a.design=net.design;
        s.accepted.reset();
        s.compatible=s.settingsMatch=s.overridesMatch=false;
        if (!a.design) {
            s.note="Waiting for host design";
            return false;
        }
        auto snap=std::make_shared<Snapshot>();
        // Do not compare site names here. A guest plays a downloaded copy of the
        // site, so a custom map's folder can differ from the host's. The session
        // is the host's own and the exact stakes must match before anything shows.
        if (!Decode(*a.design,*snap)) {
            s.note="Invalid host design. Local view.";
            return false;
        }
        if (s.host.ground!=snap->ground || s.code!=snap->code) {
            s.grid.reset();
            a.survey.reset();
        }
        s.accepted=std::move(snap);
        s.code=s.accepted->code;
        s.revision=s.accepted->revision;
        s.host=Describe(*s.accepted);
        s.inputCode=s.host.Code();
    }
    if (s.accepted) ReceiveSurvey(s);
    return changed;
}
