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
#include "script_vm_test_lib.h"
#include "script/script_api.h"

using namespace AGS::Engine;

static int HostAdd(int a, int b)
{
    return a + b;
}

static RuntimeScriptValue Sc_HostAdd(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_INT_PINT2(HostAdd);
}

TEST_F(ScriptVMTest, ReturnValue) {
    ASSERT_TRUE(CompileAndLink("int Test() { return 2 + 3; }"));
    EXPECT_EQ(RunAndGetResult("Test"), 5);
}

TEST_F(ScriptVMTest, FunctionParams) {
    ASSERT_TRUE(CompileAndLink("int Test(int a, int b) { return a - b; }"));
    EXPECT_EQ(RunAndGetResult("Test", { 7, 3 }), 4);
    ASSERT_EQ(RunFunction("Test", { 7 }), kScExecErr_InvalidArgNum);
    ASSERT_EQ(RunFunction("Unknown"), kScExecErr_FuncNotFound);
}

TEST_F(ScriptVMTest, CallHostFunction) {
    ccAddExternalStaticFunction("HostAdd", Sc_HostAdd);
    ASSERT_TRUE(CompileAndLink(
        "import int HostAdd(int a, int b);\n"
        "int Test(int a) { return HostAdd(a, 10); }"));
    EXPECT_EQ(RunAndGetResult("Test", { 5 }), 15);
}

TEST_F(ScriptVMTest, CallOtherScript) {
    ASSERT_TRUE(CompileScript("module", "int Twice(int a) { return a * 2; }"));
    ASSERT_TRUE(CompileScript("main",
        "import int Twice(int a);\n"
        "int Test(int a) { return Twice(a) + 1; }"));
    ASSERT_TRUE(LinkScripts());
    EXPECT_EQ(RunAndGetResult("Test", { 5 }), 11);
}

TEST_F(ScriptVMTest, CompileError) {
    ASSERT_FALSE(CompileScript("main", "int Test() { return unknown; }"));
}

// HostAdd and Twice are registered by the other tests, and must not be left over
TEST_F(ScriptVMTest, UnresolvedImport) {
    ASSERT_TRUE(CompileScript("main",
        "import int HostAdd(int a, int b);\n"
        "import int Twice(int a);\n"
        "int Test() { return Twice(HostAdd(1, 2)); }"));
    ASSERT_FALSE(LinkScripts());
    ASSERT_TRUE(cc_get_error().ErrorString.FindString("2 unresolved imports") != AGS::Common::String::NoIndex)
        << cc_get_error().ErrorString.GetCStr();
}

TEST_F(ScriptVMTest, RuntimeError) {
    ASSERT_TRUE(CompileAndLink(
        "int Test(int a) {\n"
        "    return 10 / a;\n"
        "}"));
    ASSERT_EQ(RunFunction("Test", { 0 }), kScExecErr_Generic);
    ASSERT_TRUE(cc_has_error());
    ASSERT_EQ(cc_get_error().Line, 2);
    // Can run again after an error
    EXPECT_EQ(RunAndGetResult("Test", { 5 }), 2);
}

// Two tests have a different type under the same name
TEST_F(ScriptVMTest, SameTypeName1) {
    ASSERT_TRUE(CompileAndLink(
        "managed struct Item { int A; };\n"
        "int Test() { Item *item = new Item; item.A = 1; return item.A; }"));
    EXPECT_EQ(RunAndGetResult("Test"), 1);
    ASSERT_EQ(RuntimeScript::GetJointRTTI()->GetTypeLookup().count("SameTypeName1/main::Item"), 1u);
}

TEST_F(ScriptVMTest, SameTypeName2) {
    ASSERT_TRUE(CompileAndLink(
        "managed struct Item { int A; int B[10]; Item *Next; };\n"
        "int Test() {\n"
        "    Item *item = new Item; item.Next = new Item; item.Next.B[9] = 2;\n"
        "    return item.Next.B[9];\n"
        "}"));
    EXPECT_EQ(RunAndGetResult("Test"), 2);
    ASSERT_EQ(RuntimeScript::GetJointRTTI()->GetTypeLookup().count("SameTypeName2/main::Item"), 1u);
}
