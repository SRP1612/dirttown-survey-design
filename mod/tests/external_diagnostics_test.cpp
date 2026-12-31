#define NOMINMAX
#include "../src/external_diagnostics.h"
#include <cassert>

int main() {
    namespace fs=std::filesystem;
    using namespace external_diagnostics;
    const path root=fs::temp_directory_path()/("sd-mailbox-"+std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(root)) return 1;
    const path dir=root/"diagnostics", status=dir/"status.json", request=dir/"bookmark.request",
               result=dir/"bookmark.result.json";
    auto read=[](const path& p) {
        std::ifstream f(p,std::ios::binary);
        return string(std::istreambuf_iterator<char>(f),{});
    };
    Mailbox box;
    auto poll=[&](uint64_t t,bool host=true) {
        return box.Poll(t,host?"host":"guest",host,Object{}.Add("host",host));
    };
    assert(!poll(0) && !fs::exists(dir));
    box.Configure(dir);
    assert(!poll(0,false) && read(status).find("\"request_id\":null")!=string::npos);
    assert(!poll(500) && box.offers.size()==1);
    const string old=box.offers.back().id;
    assert(read(status).find(old)!=string::npos);
    for (const auto& bad : {old+"\nmore",old+string(1,'\0'),string(4096,'x'),string("../status.json")}) {
        std::ofstream(request,std::ios::binary)<<bad;
        assert(!poll(box.nextPoll) && !fs::exists(request));
    }
    fs::create_hard_link(status,request);
    assert(!poll(3000) && fs::exists(request));
    fs::remove(request);
    std::ofstream(request)<<old;
    assert(!poll(10500)); // expired even when frames stop
    const string id=box.offers.back().id;
    std::ofstream(request,std::ios::binary)<<id<<"\r\n";
    assert(poll(11000) && box.active.id==id && box.offers.empty());
    box.active.queued=true;
    box.active.sequence=2;
    dump_log::Watch watch;
    const string run="C:\\game\\123\\log\\run.42.log", mark="C:\\game\\123/dumps/mark_123-20261221-170110_t987";
    for (int i=1; i<=2; ++i) {
        watch.Line(run,"mark tick 987 -> "+mark,42,11001);
        watch.Line(run,"debug dump done in 3 ms -> "+mark+".zip",42,11004);
        auto receipt=box.Completed(watch,11005);
        if (i==1) assert(!receipt);
        else {
            assert(receipt && !box.Completed(watch,11006));
            assert(!poll(11500) && !fs::exists(result));
            *receipt=1;
        }
    }
    std::ofstream(request)<<id;
    assert(!poll(12000) && !fs::exists(request));
    const auto text=read(result);
    assert(text.find(id)!=string::npos && text.find("\"journal_queued\":true")!=string::npos &&
           text.find("\"dump\":\"complete\"")!=string::npos && text.find("20261221-170110_t987.zip")!=string::npos &&
           text.find("mark_123")==string::npos && text.find("game")==string::npos);
    assert(box.offers.empty() && !poll(21000));
    std::ofstream(request)<<id;
    assert(!poll(21500) && read(result)==text);
    std::ofstream(request)<<box.offers.back().id;
    assert(poll(22000));
    assert(!poll(27000) && read(result).find("unconfirmed")!=string::npos);
    assert(!poll(33000));
    const auto stale=box.offers.back().id;
    std::ofstream(request)<<stale;
    assert(!poll(33500,false) && !poll(34000));
    std::ofstream(request)<<stale;
    assert(!poll(34500));
    std::ofstream(request)<<box.offers.back().id;
    assert(poll(35000));
    box.Configure({});
    assert(!fs::exists(status) && read(result).find("cancelled")!=string::npos);
    assert(!poll(48000) && !fs::exists(status));
    // A worker failure or timeout must never be advertised as a complete ZIP.
    box.Configure(dir);
    assert(!poll(50000));
    std::ofstream(request)<<box.offers.back().id;
    assert(poll(50500));
    box.active.sequence=watch.completedSequence;
    auto failed=box.Completed(watch,50501);
    assert(failed);
    *failed=-1;
    assert(!poll(51000) && read(result).find("zip_only")!=string::npos);
    assert(!poll(62000));
    std::ofstream(request)<<box.offers.back().id;
    assert(poll(62500));
    box.active.sequence=watch.completedSequence;
    auto late=box.Completed(watch,62501);
    assert(late && !poll(78000));
    const auto timeout=read(result);
    assert(timeout.find("attachment_unconfirmed")!=string::npos);
    *late=1;
    assert(!poll(78500) && read(result)==timeout);
    // A reader holding the last result open must not lose the new outcome.
    std::ofstream(request)<<box.offers.back().id;
    assert(poll(79000));
    box.Finish("busy");
    {
        dump_log::Handle lock{CreateFileW(result.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr)};
        assert(lock.value!=INVALID_HANDLE_VALUE);
        assert(!poll(79500) && !box.pendingResult.empty());
    }
    assert(!poll(80000) && box.pendingResult.empty() && read(result).find("busy")!=string::npos);
    fs::remove_all(root);
    puts("PASS local diagnostics, expiry, one-shot requests, ZIP worker correlation and cancellation");
}
