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
// Script VM tests: calling registered C++ functions and objects from script.
//
//=============================================================================
#include <string.h>
#include <string>
#include "script_vm_test_lib.h"
#include "ac/dynobj/cc_agsdynamicobject.h"
#include "ac/dynobj/dynobj_manager.h"
#include "script/script_api.h"

using namespace AGS::Engine;

//
// Static functions
//

static float HostHalf(float a) { return a / 2.f; }
static RuntimeScriptValue Sc_HostHalf(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_FLOAT_PFLOAT(HostHalf);
}

static std::string LastText;
static void HostText(const char *text) { LastText = text ? text : "(null)"; }
static RuntimeScriptValue Sc_HostText(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_VOID_POBJ(HostText, const char);
}

static RuntimeScriptValue Sc_HostSum(const RuntimeScriptValue *params, int32_t param_count)
{
    int sum = 0;
    for (int i = 0; i < param_count; ++i)
        sum += params[i].IValue;
    return RuntimeScriptValue().SetInt32(sum);
}

TEST_F(ScriptVMTest, HostFloat) {
    ccAddExternalStaticFunction("HostHalf", Sc_HostHalf);
    ASSERT_TRUE(CompileAndLink(R"(
        import float HostHalf(float a);
        int Test() { return HostHalf(3.0) == 1.5; }
    )"));
    EXPECT_EQ(RunAndGetResult("Test"), 1);
}

TEST_F(ScriptVMTest, HostText) {
    ccAddExternalStaticFunction("HostText", Sc_HostText);
    ASSERT_TRUE(CompileAndLink(R"(
        import void HostText(const string text);
        void Literal() { HostText("first"); HostText("second"); }
        void Null() { HostText(null); }
    )"));
    RunAndGetResult("Literal");
    EXPECT_EQ(LastText, "second");
    RunAndGetResult("Null");
    EXPECT_EQ(LastText, "(null)");
}

TEST_F(ScriptVMTest, HostVariadic) {
    ccAddExternalStaticFunction("HostSum", Sc_HostSum);
    ASSERT_TRUE(CompileAndLink(R"(
        import int HostSum(int a, ...);
        int Test() { return HostSum(1) * 100 + HostSum(1, 2, 3, HostSum(4, 5)); }
    )"));
    EXPECT_EQ(RunAndGetResult("Test"), 115);
}

//
// Managed object
//

struct Counter final : AGSCCDynamicObject
{
    static int Alive;
    int Value = 0;
    int Items[3] = {};

    Counter(int value) : Value(value) { Alive++; }
    ~Counter() { Alive--; }

    const char *GetType() override { return "Counter"; }
    int Dispose(void *address, bool /*force*/) override { delete static_cast<Counter*>(address); return 1; }
    void Unserialize(int, AGS::Common::Stream*, size_t) override {}
    size_t CalcSerializeSize(const void*) override { return 0; }
    void Serialize(const void*, AGS::Common::Stream*) override {}
};
int Counter::Alive = 0;

static Counter *Counter_Create(int value)
{
    if (value < 0)
        return nullptr;
    Counter *obj = new Counter(value);
    ccRegisterManagedObject(obj, obj);
    return obj;
}
static void Counter_Add(Counter *self, int value) { self->Value += value; }
static int Counter_GetValue(Counter *self) { return self->Value; }
static void Counter_SetValue(Counter *self, int value) { self->Value = value; }
static int Counter_GetItems(Counter *self, int index) { return self->Items[index]; }
static void Counter_SetItems(Counter *self, int index, int value) { self->Items[index] = value; }
static int Counter_Same(Counter *a, Counter *b) { return a == b; }

static RuntimeScriptValue Sc_Counter_Create(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_OBJAUTO_PINT(Counter, Counter_Create);
}
static RuntimeScriptValue Sc_Counter_Add(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(Counter, Counter_Add);
}
static RuntimeScriptValue Sc_Counter_GetValue(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(Counter, Counter_GetValue);
}
static RuntimeScriptValue Sc_Counter_SetValue(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(Counter, Counter_SetValue);
}
static RuntimeScriptValue Sc_Counter_GetItems(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT_PINT(Counter, Counter_GetItems);
}
static RuntimeScriptValue Sc_Counter_SetItems(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT2(Counter, Counter_SetItems);
}
static RuntimeScriptValue Sc_Counter_Same(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT_POBJ(Counter, Counter_Same, Counter);
}

static const char *CounterHeader = R"(
    builtin managed struct Counter {
        import static Counter *Create(int value);
        import void Add(int value);
        import int Same(Counter *other);
        import attribute int Value;
        import attribute int Items[];
    };
)";

static void RegisterCounter()
{
    ScFnRegister counter_api[] = {
        { "Counter::Create", API_FN_PAIR(Counter_Create) },
        { "Counter::Add", API_FN_PAIR(Counter_Add) },
        { "Counter::Same", API_FN_PAIR(Counter_Same) },
        { "Counter::get_Value", API_FN_PAIR(Counter_GetValue) },
        { "Counter::set_Value", API_FN_PAIR(Counter_SetValue) },
        { "Counter::geti_Items", API_FN_PAIR(Counter_GetItems) },
        { "Counter::seti_Items", API_FN_PAIR(Counter_SetItems) },
    };
    ccAddExternalFunctions(counter_api);
}

TEST_F(ScriptVMTest, HostObjectMembers) {
    RegisterCounter();
    ASSERT_TRUE(CompileAndLink(std::string(CounterHeader) + R"(
        int Test() {
            Counter *c = Counter.Create(1);
            c.Add(10);
            c.Value += 100;
            c.Items[2] = 1000;
            return c.Value + c.Items[2] + c.Items[1];
        }
        int Pass() {
            Counter *a = Counter.Create(1);
            Counter *b = Counter.Create(1);
            Counter *c = a;
            return a.Same(c) * 10 + a.Same(b) + (a == c) * 100;
        }
        int Null() { Counter *c = Counter.Create(-1); return c == null; }
    )"));
    EXPECT_EQ(RunAndGetResult("Test"), 1111);
    EXPECT_EQ(RunAndGetResult("Pass"), 110);
    EXPECT_EQ(RunAndGetResult("Null"), 1);
}

TEST_F(ScriptVMTest, HostObjectLifetime) {
    RegisterCounter();
    ASSERT_EQ(Counter::Alive, 0);
    ASSERT_TRUE(CompileAndLink(std::string(CounterHeader) + R"(
        Counter *global;
        void Local() { Counter *c = Counter.Create(1); }
        void Keep() { global = Counter.Create(2); }
        int Get() { return global.Value; }
        void Release() { global = null; }
    )"));
    RunAndGetResult("Local");
    EXPECT_EQ(Counter::Alive, 0);
    RunAndGetResult("Keep");
    EXPECT_EQ(Counter::Alive, 1);
    RunAndGetResult("Keep"); // the first object is released when replaced
    EXPECT_EQ(Counter::Alive, 1);
    EXPECT_EQ(RunAndGetResult("Get"), 2);
    RunAndGetResult("Release");
    EXPECT_EQ(Counter::Alive, 0);
}

TEST_F(ScriptVMTest, HostObjectVariable) {
    RegisterCounter();
    Counter *obj = new Counter(5);
    int32_t handle = ccRegisterManagedObjectAndRef(obj, obj);
    ccAddExternalScriptObjectHandle("counter", &handle);
    ASSERT_TRUE(CompileAndLink(std::string(CounterHeader) + R"(
        import readonly Counter *counter;
        int Test() { counter.Add(1); return counter.Value; }
    )"));
    EXPECT_EQ(RunAndGetResult("Test"), 6);
    EXPECT_EQ(obj->Value, 6);
}

//
// Running script from a function called by script
//

static ScriptThread *NestedThread;
static const RuntimeScript *NestedScript;
static ScriptExecError NestedResult;
static int HostRun(int value)
{
    const RuntimeScriptValue param(value);
    NestedResult = scriptExecutor->Run(NestedThread, NestedScript, "Nested", &param, 1);
    return scriptExecutor->GetReturnValue();
}
static RuntimeScriptValue Sc_HostRun(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_INT_PINT(HostRun);
}

static const char *NestedSource = R"(
    import int HostRun(int value);
    int Nested(int depth) {
        int local = depth * 10;
        if (depth > 1) return local + HostRun(depth - 1);
        return local;
    }
    int Test(int a) { int local = a; int r = HostRun(3); return r * (local == a); }
)";

TEST_F(ScriptVMTest, NestedRunSameThread) {
    ccAddExternalStaticFunction("HostRun", Sc_HostRun);
    ASSERT_TRUE(CompileAndLink(NestedSource));
    NestedThread = &_thread;
    NestedScript = _scripts[0].get();
    EXPECT_EQ(RunAndGetResult("Test", { 7 }), 30 + 20 + 10);
    EXPECT_FALSE(scriptExecutor->IsRunning());
}

TEST_F(ScriptVMTest, NestedRunOtherThread) {
    ccAddExternalStaticFunction("HostRun", Sc_HostRun);
    ASSERT_TRUE(CompileAndLink(NestedSource));
    ScriptThread other("Other");
    NestedThread = &other;
    NestedScript = _scripts[0].get();
    EXPECT_EQ(RunAndGetResult("Test", { 7 }), 30 + 20 + 10);
    EXPECT_FALSE(other.IsBusy());
    EXPECT_FALSE(_thread.IsBusy());
}

static RuntimeScriptValue Sc_HostAbort(const RuntimeScriptValue* /*params*/, int32_t /*param_count*/)
{
    scriptExecutor->Abort();
    return RuntimeScriptValue().SetInt32(0);
}

TEST_F(ScriptVMTest, Abort) {
    ccAddExternalStaticFunction("HostAbort", Sc_HostAbort);
    ASSERT_TRUE(CompileAndLink(R"(
        import void HostAbort();
        int step;
        void Test() { step = 1; HostAbort(); step = 2; }
        int GetStep() { return step; }
    )"));
    EXPECT_EQ(RunFunction("Test"), kScExecErr_Aborted);
    // Can run again after an abort
    EXPECT_EQ(RunAndGetResult("GetStep"), 1);
}

//
// Plugin functions: called directly, without a function that translates arguments
//

static int PluginSub(int a, int b) { return a - b; }
static int PluginNine(int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
    return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + i * 9;
}
static int PluginTextLen(const char *text, int add) { return static_cast<int>(strlen(text)) + add; }

TEST_F(ScriptVMTest, PluginFunctions) {
    ccAddExternalPluginFunction("PluginSub", reinterpret_cast<void*>(PluginSub));
    ccAddExternalPluginFunction("PluginNine", reinterpret_cast<void*>(PluginNine));
    ccAddExternalPluginFunction("PluginTextLen", reinterpret_cast<void*>(PluginTextLen));
    ASSERT_TRUE(CompileAndLink(R"(
        import int PluginSub(int a, int b);
        import int PluginNine(int a, int b, int c, int d, int e, int f, int g, int h, int i);
        import int PluginTextLen(const string text, int add);
        int Sub(int a, int b) { return PluginSub(a, b); }
        int Nine() { return PluginNine(1, 1, 1, 1, 1, 1, 1, 1, 2); }
        int TextLen() { return PluginTextLen("hello", 10); }
    )"));
    EXPECT_EQ(RunAndGetResult("Sub", { 10, 3 }), 7);
    EXPECT_EQ(RunAndGetResult("Sub", { 3, 10 }), -7);
    EXPECT_EQ(RunAndGetResult("Nine"), 54);
    EXPECT_EQ(RunAndGetResult("TextLen"), 15);
}

static int PluginMember(Counter *self, int a, int b, int c, int d, int e, int f, int g, int h)
{
    return self->Value + a + b + c + d + e + f + g + h * 10;
}

TEST_F(ScriptVMTest, PluginArgumentLimit) {
    RegisterCounter();
    ccAddExternalPluginFunction("Counter::Eight", reinterpret_cast<void*>(PluginMember));
    // These are never called
    ccAddExternalPluginFunction("Counter::Nine", reinterpret_cast<void*>(PluginMember));
    ccAddExternalPluginFunction("PluginTen", reinterpret_cast<void*>(PluginNine));
    ASSERT_TRUE(CompileAndLink(R"(
        builtin managed struct Counter {
            import static Counter *Create(int value);
            import int Eight(int a, int b, int c, int d, int e, int f, int g, int h);
            import int Nine(int a, int b, int c, int d, int e, int f, int g, int h, int i);
        };
        import int PluginTen(int a, int b, int c, int d, int e, int f, int g, int h, int i, int j);
        int Eight() { Counter *c = Counter.Create(100); return c.Eight(1, 1, 1, 1, 1, 1, 1, 2); }
        int Nine() { Counter *c = Counter.Create(100); return c.Nine(1, 1, 1, 1, 1, 1, 1, 1, 1); }
        int Ten() { return PluginTen(1, 1, 1, 1, 1, 1, 1, 1, 1, 1); }
    )"));
    // Limit is 9 arguments, and the object counts as one
    EXPECT_EQ(RunAndGetResult("Eight"), 127);
    EXPECT_TRUE(RunFailsWithError("Nine", {}, "Too many arguments in call to plugin function"));
    EXPECT_TRUE(RunFailsWithError("Ten", {}, "Too many arguments in call to plugin function"));
}
