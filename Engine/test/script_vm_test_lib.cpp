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
#include "ac/dynobj/dynobj_manager.h"
#include "script2/cs_compiler.h"

using namespace AGS::Engine;
using std::string;
using std::unique_ptr;
using std::vector;
using ::testing::AssertionFailure;
using ::testing::AssertionResult;
using ::testing::AssertionSuccess;

extern void RegisterDynamicArrayAPI();

void ScriptVMTest::SetUp()
{
    cc_clear_error();
    RegisterDynamicArrayAPI();
    scriptExecutor.reset(new ScriptExecutor());
    ccSetScriptAliveTimer(1000 / 60u, 1000u, 150000u); // same as in the engine
}

void ScriptVMTest::TearDown()
{
    scriptExecutor.reset();
    ccUnregisterAllObjects(); // disposing objects may require script's type info
    ccRemoveAllSymbols();
    simp_for_plugin.Clear();
    _scripts.clear();
    cc_clear_error();
}

AssertionResult ScriptVMTest::CompileScript(const string &name, const string &source)
{
    const auto *test_info = ::testing::UnitTest::GetInstance()->current_test_info();
    const string full_name = string(test_info->name()) + "/" + name;
    // Same options as set by the Editor
    const uint64_t options = SCOPT_EXPORTALL | SCOPT_LINENUMBERS | SCOPT_RTTI | SCOPT_RTTIOPS
        | SCOPT_SCRIPT_TOC | SCOPT_UTF8;
    // Section name is what identifies the script in RTTI and in the call stack.
    // The script must follow a header, because the first section is always unnamed in the bytecode.
    const string section =
        "\"__NEWSCRIPTSTART_Header\"\n"
        "enum bool { false = 0, true = 1 };\n"
        "\"__NEWSCRIPTSTART_" + full_name + "\"\n";
    AGS::MessageHandler mh;
    unique_ptr<ccScript> compiled(ccCompileText2(section + source, full_name, options, mh));
    if (!compiled || mh.HasError())
        return AssertionFailure() << full_name << " line " << mh.GetError().Lineno
            << ": " << mh.GetError().Message;

    unique_ptr<RuntimeScript> script = RuntimeScript::Create(compiled.get());
    if (!script)
        return AssertionFailure() << cc_get_error().ErrorString.GetCStr();
    _scripts.push_back(std::move(script));
    return AssertionSuccess();
}

AssertionResult ScriptVMTest::LinkScripts()
{
    ccSetOption(SCOPT_AUTOIMPORT, 1);
    for (auto &script : _scripts)
        script->RegisterExports(simp);
    ccSetOption(SCOPT_AUTOIMPORT, 0);

    vector<const RuntimeScript*> scripts;
    for (auto &script : _scripts)
    {
        if (!script->ResolveImports(simp))
            return AssertionFailure() << cc_get_error().ErrorString.GetCStr();
        scripts.push_back(script.get());
    }
    RuntimeScript::GenerateRTTIHelper(&scripts);
    return AssertionSuccess();
}

AssertionResult ScriptVMTest::CompileAndLink(const string &source)
{
    const auto result = CompileScript("main", source);
    return result ? LinkScripts() : result;
}

ScriptExecError ScriptVMTest::RunFunction(const char *func_name, const vector<RuntimeScriptValue> &params)
{
    for (auto &script : _scripts)
    {
        const ScriptExecError result = scriptExecutor->Run(&_thread, script.get(), func_name,
            params.data(), params.size());
        if (result != kScExecErr_FuncNotFound)
            return result;
    }
    return kScExecErr_FuncNotFound;
}

int ScriptVMTest::RunAndGetResult(const char *func_name, const vector<RuntimeScriptValue> &params)
{
    EXPECT_EQ(RunFunction(func_name, params), kScExecErr_None)
        << func_name << ": " << cc_get_error().ErrorString.GetCStr();
    return scriptExecutor->GetReturnValue();
}

AssertionResult ScriptVMTest::RunFailsWithError(const char *func_name,
    const vector<RuntimeScriptValue> &params, const char *error_text)
{
    const ScriptExecError result = RunFunction(func_name, params);
    if (result != kScExecErr_Generic)
        return AssertionFailure() << func_name << ": result code is " << result;
    const auto &error = cc_get_error().ErrorString;
    if (error.FindString(error_text) == AGS::Common::String::NoIndex)
        return AssertionFailure() << func_name << ": actual error: " << error.GetCStr();
    return AssertionSuccess();
}
