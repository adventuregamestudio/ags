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
// Script VM tests: basic language features.
//
//=============================================================================
#include "script_vm_test_lib.h"

static RuntimeScriptValue Float(float value)
{
    return RuntimeScriptValue().SetFloat(value);
}

TEST_F(ScriptVMTest, IntOperators) {
    ASSERT_TRUE(AddScript("main", R"(
        int Add(int a, int b) { return a + b; }
        int Sub(int a, int b) { return a - b; }
        int Mul(int a, int b) { return a * b; }
        int Div(int a, int b) { return a / b; }
        int Mod(int a, int b) { return a % b; }
        int And(int a, int b) { return a & b; }
        int Or(int a, int b)  { return a | b; }
        int Xor(int a, int b) { return a ^ b; }
        int Shl(int a, int b) { return a << b; }
        int Shr(int a, int b) { return a >> b; }
        int Neg(int a) { return -a; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Add", { 7, -3 }), 4);
    EXPECT_EQ(Call("Sub", { 7, -3 }), 10);
    EXPECT_EQ(Call("Mul", { 7, -3 }), -21);
    EXPECT_EQ(Call("Div", { 7, -3 }), -2);
    EXPECT_EQ(Call("Mod", { -7, 3 }), -1);
    EXPECT_EQ(Call("And", { 12, 10 }), 8);
    EXPECT_EQ(Call("Or", { 12, 10 }), 14);
    EXPECT_EQ(Call("Xor", { 12, 10 }), 6);
    EXPECT_EQ(Call("Shl", { 3, 4 }), 48);
    EXPECT_EQ(Call("Shr", { 48, 4 }), 3);
    EXPECT_EQ(Call("Neg", { 5 }), -5);
}

TEST_F(ScriptVMTest, IntComparison) {
    // Every comparison is a bit in the result
    ASSERT_TRUE(AddScript("main", R"(
        int Test(int a, int b) {
            return (a == b) + (a != b) * 2 + (a < b) * 4 + (a <= b) * 8 + (a > b) * 16 + (a >= b) * 32;
        }
        int Not(int a) { return !a; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Test", { 1, 1 }), 1 + 8 + 32);
    EXPECT_EQ(Call("Test", { -1, 1 }), 2 + 4 + 8);
    EXPECT_EQ(Call("Test", { 1, -1 }), 2 + 16 + 32);
    EXPECT_EQ(Call("Not", { 0 }), 1);
    EXPECT_EQ(Call("Not", { 5 }), 0);
}

TEST_F(ScriptVMTest, FloatOperators) {
    ASSERT_TRUE(AddScript("main", R"(
        int Test(float a, float b) {
            int r = (a + b == 2.0) + (a - b == 1.0) * 2 + (a * b == 0.75) * 4 + (a / b == 3.0) * 8;
            if (a > b) r += 16;
            if (a >= b) r += 32;
            if (a < b) r += 64;
            if (a <= b) r += 128;
            return r;
        }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Test", { Float(1.5f), Float(0.5f) }), 1 + 2 + 4 + 8 + 16 + 32);
}

TEST_F(ScriptVMTest, ShortCircuit) {
    ASSERT_TRUE(AddScript("main", R"(
        int calls;
        int Count(int result) { calls++; return result; }
        int And(int a, int b) { calls = 0; int r = Count(a) && Count(b); return calls * 10 + r; }
        int Or(int a, int b)  { calls = 0; int r = Count(a) || Count(b); return calls * 10 + r; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("And", { 0, 1 }), 10);
    EXPECT_EQ(Call("And", { 1, 1 }), 21);
    EXPECT_EQ(Call("Or", { 1, 0 }), 11);
    EXPECT_EQ(Call("Or", { 0, 0 }), 20);
}

TEST_F(ScriptVMTest, Loops) {
    ASSERT_TRUE(AddScript("main", R"(
        int For(int n) {
            int sum = 0;
            for (int i = 0; i < n; i++) {
                if (i == 2) continue;
                if (i == 5) break;
                sum += i;
            }
            return sum;
        }
        int While(int n) { int count = 0; while (n > 0) { n = n / 2; count++; } return count; }
        int DoWhile(int n) { int count = 0; do { count++; n--; } while (n > 0); return count; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("For", { 4 }), 0 + 1 + 3);
    EXPECT_EQ(Call("For", { 100 }), 0 + 1 + 3 + 4);
    EXPECT_EQ(Call("While", { 0 }), 0);
    EXPECT_EQ(Call("While", { 8 }), 4);
    EXPECT_EQ(Call("DoWhile", { 0 }), 1);
    EXPECT_EQ(Call("DoWhile", { 3 }), 3);
}

TEST_F(ScriptVMTest, Switch) {
    ASSERT_TRUE(AddScript("main", R"(
        int Test(int a) {
            int r = 0;
            switch (a) {
            case 1: r += 1;
            case 2: r += 10; break;
            default: r = -1; break;
            }
            return r;
        }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Test", { 1 }), 11);
    EXPECT_EQ(Call("Test", { 2 }), 10);
    EXPECT_EQ(Call("Test", { 3 }), -1);
}

TEST_F(ScriptVMTest, Recursion) {
    ASSERT_TRUE(AddScript("main",
        "int Fact(int n) { if (n <= 1) return 1; return n * Fact(n - 1); }"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Fact", { 10 }), 3628800);
}

TEST_F(ScriptVMTest, GlobalsKeepValue) {
    ASSERT_TRUE(AddScript("main", R"(
        int counter = 100;
        int history[3];
        int Next() { history[counter - 100] = counter; counter++; return counter; }
        int Sum() { return history[0] + history[1] + history[2]; }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Next"), 101);
    EXPECT_EQ(Call("Next"), 102);
    EXPECT_EQ(Call("Sum"), 100 + 101 + 0);
}

TEST_F(ScriptVMTest, SmallIntTypes) {
    // char is unsigned 8-bit, short is signed 16-bit
    ASSERT_TRUE(AddScript("main", R"(
        char c[4];
        short s[4];
        int Char(int a) { c[0] = 1; c[2] = 2; c[1] = a; return c[1] * (c[0] == 1 && c[2] == 2); }
        int Short(int a) { s[0] = 1; s[2] = 2; s[1] = a; return s[1] * (s[0] == 1 && s[2] == 2); }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Char", { 200 }), 200);
    EXPECT_EQ(Call("Char", { 257 }), 1);
    EXPECT_EQ(Call("Short", { -5 }), -5);
    EXPECT_EQ(Call("Short", { 65537 }), 1);
}

TEST_F(ScriptVMTest, Structs) {
    ASSERT_TRUE(AddScript("main", R"(
        struct Inner { int A; int B[3]; };
        struct Outer { char C; Inner In[2]; int Total(); };
        int Outer::Total() { return this.C + this.In[0].A + this.In[1].B[2]; }
        Outer global;
        int Global(int a) { global.C = 1; global.In[0].A = 10; global.In[1].B[2] = a; return global.Total(); }
        int Local(int a) { Outer local; local.In[1].B[2] = a; return local.Total(); }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Global", { 100 }), 111);
    // Local memory is zeroed, and is separate from the global variable
    EXPECT_EQ(Call("Local", { 5 }), 5);
    EXPECT_EQ(Call("Local", { 6 }), 6);
}

TEST_F(ScriptVMTest, ImportVariable) {
    ASSERT_TRUE(AddScript("module", R"(
        int shared = 5;
        export shared;
        int GetShared() { return shared; }
    )"));
    ASSERT_TRUE(AddScript("main", R"(
        import int shared;
        import int GetShared();
        int Test(int a) { shared += a; return GetShared(); }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("Test", { 2 }), 7);
}

TEST_F(ScriptVMTest, ScriptsCallEachOther) {
    ASSERT_TRUE(AddScript("odd", R"(
        import int IsEven(int n);
        int IsOdd(int n) { if (n == 0) return 0; return IsEven(n - 1); }
    )"));
    ASSERT_TRUE(AddScript("even", R"(
        import int IsOdd(int n);
        int IsEven(int n) { if (n == 0) return 1; return IsOdd(n - 1); }
    )"));
    ASSERT_TRUE(Link());
    EXPECT_EQ(Call("IsEven", { 10 }), 1);
    EXPECT_EQ(Call("IsEven", { 7 }), 0);
    EXPECT_EQ(Call("IsOdd", { 7 }), 1);
}
