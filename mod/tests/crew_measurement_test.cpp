#include "../src/crew_measurement.h"
#include <cassert>
#include <iostream>

int main() {
    stake::Design pad;
    const stake::Stick points[] = {
        {0, 0, 10, 10, 0, 1}, {4, 0, 10, 10, 0, 2},
        {4, 4, 10, 10, 0, 3}, {0, 4, 10, 10, 0, 4},
    };
    stake::AddArea(pad, 1, true, points, std::size(points));
    vol::Params params;
    params.cell = 1;
    params.tolerance = 0.09;
    params.remaining = true;
    vol::Job job;
    assert(job.Start(pad, params));
    const auto started = job.Result().startedMs;
    assert(started > 0);
    auto finish = [&](const vol::Ground& ground) {
        while (job.Running()) job.Step(ground, 200);
        assert(job.Done() && job.Result().f.size() == 1);
    };
    finish([](float, float, float* y) { *y = 10.03125f; return true; });
    const auto& row = job.Result().f.front();
    assert(row.cells == 16 && row.onGrade == 16 && row.missing == 0);
    assert(row.cut == 0 && row.fill == 0 && row.maxFootprintError == 0.03125);
    assert(job.Result().total.maxFootprintError == row.maxFootprintError);
    assert(job.Result().startedMs == started);
    const auto json = crew_measurement::Json(0x0123456789abcdef, 0xfedcba9876543210, "12345678", 2, started, params.tolerance, row);
    assert(json.find("\"site\":\"0123456789abcdef\"") != std::string::npos);
    assert(json.find("\"element\":\"pad:Blue\"") != std::string::npos);
    assert(json.find("\"fingerprint\":\"fedcba9876543210\"") != std::string::npos);
    assert(json.find("\"tolerance_m\":0.09") != std::string::npos);
    assert(json.find("\"max_error_m\":0.03125") != std::string::npos);

    assert(job.Start(pad, params));
    finish([](float x, float z, float* y) {
        if (x < 1 && z < 1) return false;
        *y = x < 1 ? 9.75f : 10.03125f;
        return true;
    });
    const auto& partial = job.Result().f.front();
    assert(partial.cells == 16 && partial.onGrade == 12 && partial.missing == 1);
    assert(partial.cut == 0 && partial.fill == 0.75 && partial.maxFootprintError == 0.25);
    auto sample = crew_measurement::Json(0x0123456789abcdef, 0xfedcba9876543210, "12345678", 2,
                                         job.Result().startedMs, params.tolerance, partial);
    assert(sample.find("\"missing\":1") != std::string::npos);
    assert(sample.find("\"fill_m3\":0.75") != std::string::npos);
    auto inconsistent = partial;
    inconsistent.maxFootprintError = 0;
    assert(crew_measurement::Json(1, 1, "12345678", 2, started, params.tolerance, inconsistent).empty());
    assert(crew_measurement::Json(1, 0, "12345678", 2, started, params.tolerance, partial).empty());

    job.Cancel();
    assert(job.Result().startedMs == 0);
    std::cout << "Crew measurement records actual footprint error, retained grade counts and missing cells.\n";
}
