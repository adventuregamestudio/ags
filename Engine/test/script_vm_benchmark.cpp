//=============================================================================
//
// Adventure Game Studio (AGS)
//
// Copyright (C) 1999-2011 Chris Jones and 2011-2026 various contributors
// The full list of copyright holders can be found in the Copyright.txt
// file, which is part of this source code distribution.
//
// The AGS source code is provided under the Artistic License 2.0.
// A copy of this license can be found in the file License.txt and at
// https://opensource.org/license/artistic-2-0/
//
//=============================================================================
//
// Script VM speed measurements. Not run by default, and never fail because of
// the speed. Use a Release build and run with:
//     --gtest_also_run_disabled_tests --gtest_filter=ScriptVMBenchmark.*
//
//=============================================================================
#include <algorithm>
#include <chrono>
#include <stdio.h>
#include "script_vm_test_lib.h"
#include "script/script_api.h"

class ScriptVMBenchmark : public ScriptVMTest
{
protected:
    // Runs script function "Test" many times, and prints time per loop iteration;
    // the function must do the given number of iterations and return that number
    void Measure(const char *name)
    {
        const int iterations = 100000; // must be less than the limit for a hung script
        const int runs = 51;
        std::vector<double> times;
        for (int i = 0; i < runs; ++i)
        {
            const auto start = std::chrono::steady_clock::now();
            const int result = RunAndGetResult("Test", { iterations });
            const std::chrono::duration<double, std::nano> time = std::chrono::steady_clock::now() - start;
            ASSERT_EQ(result, iterations);
            times.push_back(time.count() / iterations);
        }
        std::sort(times.begin(), times.end());
        printf("%-14s median %7.1f ns, fastest %7.1f ns\n", name, times[runs / 2], times[0]);
    }
};

TEST_F(ScriptVMBenchmark, DISABLED_Loop) {
    ASSERT_TRUE(CompileAndLink(
        "int Test(int n) { int sum = 0; for (int i = 0; i < n; i++) sum = sum + 1; return sum; }"));
    Measure("Loop");
}

TEST_F(ScriptVMBenchmark, DISABLED_ScriptCall) {
    ASSERT_TRUE(CompileAndLink(R"(
        int Add(int a, int b) { return a + b; }
        int Test(int n) { int sum = 0; for (int i = 0; i < n; i++) sum = Add(sum, 1); return sum; }
    )"));
    Measure("ScriptCall");
}

static int HostAdd(int a, int b) { return a + b; }
static RuntimeScriptValue Sc_HostAdd(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_INT_PINT2(HostAdd);
}

TEST_F(ScriptVMBenchmark, DISABLED_HostCall) {
    ccAddExternalStaticFunction("HostAdd", Sc_HostAdd);
    ASSERT_TRUE(CompileAndLink(R"(
        import int HostAdd(int a, int b);
        int Test(int n) { int sum = 0; for (int i = 0; i < n; i++) sum = HostAdd(sum, 1); return sum; }
    )"));
    Measure("HostCall");
}

TEST_F(ScriptVMBenchmark, DISABLED_CreateObject) {
    ASSERT_TRUE(CompileAndLink(R"(
        managed struct Item { int Value; };
        int Test(int n) {
            int sum = 0;
            for (int i = 0; i < n; i++) { Item *item = new Item; item.Value = 1; sum += item.Value; }
            return sum;
        }
    )"));
    Measure("CreateObject");
}
