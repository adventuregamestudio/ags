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
// Script VM tests: runtime errors.
//
//=============================================================================
#include "script_vm_test_lib.h"

using namespace AGS::Engine;

TEST_F(ScriptVMTest, NullPointer) {
    ASSERT_TRUE(CompileAndLink(R"(
        managed struct Item { int Value; };
        Item *item;
        int array[];
        int Read() { return item.Value; }
        int ReadArray() { return array[0]; }
    )"));
    EXPECT_TRUE(RunFailsWithError("Read", {}, "Null pointer referenced"));
    EXPECT_TRUE(cc_get_error().IsUserError);
    EXPECT_TRUE(RunFailsWithError("ReadArray", {}, "Null pointer referenced"));
}

TEST_F(ScriptVMTest, ArrayBounds) {
    ASSERT_TRUE(CompileAndLink(R"(
        int fixed[3];
        int Fixed(int i) { return fixed[i]; }
        int Dynamic(int i) { int array[] = new int[4]; return array[i]; }
        int NewArray(int n) { int array[] = new int[n]; return array.Length; }
    )"));
    EXPECT_EQ(RunAndGetResult("Fixed", { 2 }), 0);
    EXPECT_TRUE(RunFailsWithError("Fixed", { 3 }, "Array index out of bounds (index: 3, bounds: 0..2)"));
    EXPECT_TRUE(RunFailsWithError("Fixed", { -1 }, "Array index out of bounds (index: -1, bounds: 0..2)"));
    EXPECT_EQ(RunAndGetResult("Dynamic", { 3 }), 0);
    EXPECT_TRUE(RunFailsWithError("Dynamic", { 4 }, "Array index out of bounds (index: 4, bounds: 0..3)"));
    EXPECT_TRUE(RunFailsWithError("Dynamic", { -1 }, "Array index out of bounds (index: -1, bounds: 0..3)"));
    EXPECT_TRUE(RunFailsWithError("NewArray", { -1 }, "Invalid size for dynamic array"));
}

TEST_F(ScriptVMTest, DivideByZero) {
    ASSERT_TRUE(CompileAndLink(R"(
        int Div(int a) { return 1 / a; }
        int Mod(int a) { return 1 % a; }
        int DivFloat(float a) { return 1.0 / a > 0.0; }
    )"));
    EXPECT_TRUE(RunFailsWithError("Div", { 0 }, "Integer divide by zero"));
    EXPECT_TRUE(RunFailsWithError("Mod", { 0 }, "Integer divide by zero"));
    EXPECT_TRUE(RunFailsWithError("DivFloat", { RuntimeScriptValue().SetFloat(0.f) }, "Floating point divide by zero"));
}

TEST_F(ScriptVMTest, HungLoop) {
    ASSERT_TRUE(CompileAndLink(R"(
        int Loop(int n) { int i = 0; while (i < n) i++; return i; }
        int noloopcheck LoopNoCheck(int n) { int i = 0; while (i < n) i++; return i; }
    )"));
    EXPECT_EQ(RunAndGetResult("Loop", { 150000 }), 150000);
    EXPECT_TRUE(RunFailsWithError("Loop", { 150001 }, "Script appears to be hung"));
    EXPECT_EQ(RunAndGetResult("LoopNoCheck", { 150001 }), 150001);
}

TEST_F(ScriptVMTest, EndlessRecursion) {
    ASSERT_TRUE(CompileAndLink("int Test(int a) { return Test(a + 1); }"));
    EXPECT_TRUE(RunFailsWithError("Test", { 0 }, "stack overflow"));
}

TEST_F(ScriptVMTest, CallStack) {
    ASSERT_TRUE(CompileScript("module",
        "int Fail(int a) {\n"
        "    return 1 / a;\n"
        "}\n"));
    ASSERT_TRUE(CompileScript("main",
        "import int Fail(int a);\n"
        "int Middle(int a) {\n"
        "    return Fail(a);\n"
        "}\n"
        "int Test(int a) {\n"
        "    int b = a;\n"
        "    return Middle(b);\n"
        "}\n"));
    ASSERT_TRUE(LinkScripts());
    EXPECT_EQ(RunFunction("Test", { 0 }), kScExecErr_Generic);
    EXPECT_STREQ(cc_get_error().CallStack.GetCStr(),
        "in the active script:\n"
        "in \"CallStack/module\", line 2\n"
        "from \"CallStack/main\", line 3\n"
        "from \"CallStack/main\", line 7\n");
}
