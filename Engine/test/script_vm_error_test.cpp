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

// Tells if the last error message has the given text
static ::testing::AssertionResult ErrorHas(const char *text)
{
    const auto &error = cc_get_error().ErrorString;
    if (error.FindString(text) != AGS::Common::String::NoIndex)
        return ::testing::AssertionSuccess();
    return ::testing::AssertionFailure() << "actual error: " << error.GetCStr();
}

TEST_F(ScriptVMTest, NullPointer) {
    ASSERT_TRUE(AddScript("main", R"(
        managed struct Item { int Value; };
        Item *item;
        int array[];
        int Read() { return item.Value; }
        int ReadArray() { return array[0]; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Run("Read"), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Null pointer referenced"));
    EXPECT_TRUE(cc_get_error().IsUserError);
    EXPECT_EQ(Run("ReadArray"), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Null pointer referenced"));
}

TEST_F(ScriptVMTest, ArrayBounds) {
    ASSERT_TRUE(AddScript("main", R"(
        int fixed[3];
        int Fixed(int i) { return fixed[i]; }
        int Dynamic(int i) { int array[] = new int[4]; return array[i]; }
        int NewArray(int n) { int array[] = new int[n]; return array.Length; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Fixed", { 2 }), 0);
    EXPECT_EQ(Run("Fixed", { 3 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Array index out of bounds (index: 3, bounds: 0..2)"));
    EXPECT_EQ(Run("Fixed", { -1 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Array index out of bounds (index: -1, bounds: 0..2)"));
    EXPECT_EQ(Call("Dynamic", { 3 }), 0);
    EXPECT_EQ(Run("Dynamic", { 4 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Array index out of bounds (index: 4, bounds: 0..3)"));
    EXPECT_EQ(Run("Dynamic", { -1 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Array index out of bounds (index: -1, bounds: 0..3)"));
    EXPECT_EQ(Run("NewArray", { -1 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Invalid size for dynamic array"));
}

TEST_F(ScriptVMTest, DivideByZero) {
    ASSERT_TRUE(AddScript("main", R"(
        int Div(int a) { return 1 / a; }
        int Mod(int a) { return 1 % a; }
        int DivFloat(float a) { return 1.0 / a > 0.0; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Run("Div", { 0 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Integer divide by zero"));
    EXPECT_EQ(Run("Mod", { 0 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Integer divide by zero"));
    EXPECT_EQ(Run("DivFloat", { RuntimeScriptValue().SetFloat(0.f) }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Floating point divide by zero"));
}

TEST_F(ScriptVMTest, HungLoop) {
    ASSERT_TRUE(AddScript("main", R"(
        int Loop(int n) { int i = 0; while (i < n) i++; return i; }
        int noloopcheck LoopNoCheck(int n) { int i = 0; while (i < n) i++; return i; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Loop", { 150000 }), 150000);
    EXPECT_EQ(Run("Loop", { 150001 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("Script appears to be hung"));
    EXPECT_EQ(Call("LoopNoCheck", { 150001 }), 150001);
}

TEST_F(ScriptVMTest, EndlessRecursion) {
    ASSERT_TRUE(AddScript("main", "int Test(int a) { return Test(a + 1); }"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Run("Test", { 0 }), kScExecErr_Generic);
    EXPECT_TRUE(ErrorHas("stack overflow"));
}

TEST_F(ScriptVMTest, CallStack) {
    ASSERT_TRUE(AddScript("module",
        "int Fail(int a) {\n"
        "    return 1 / a;\n"
        "}\n"));
    ASSERT_TRUE(AddScript("main",
        "import int Fail(int a);\n"
        "int Middle(int a) {\n"
        "    return Fail(a);\n"
        "}\n"
        "int Test(int a) {\n"
        "    int b = a;\n"
        "    return Middle(b);\n"
        "}\n"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Run("Test", { 0 }), kScExecErr_Generic);
    EXPECT_STREQ(cc_get_error().CallStack.GetCStr(),
        "in the active script:\n"
        "in \"CallStack/module\", line 2\n"
        "from \"CallStack/main\", line 3\n"
        "from \"CallStack/main\", line 7\n");
}
