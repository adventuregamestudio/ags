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
// Compiles AGS script and runs it in the script executor.
//
//=============================================================================
#include <memory>
#include "gtest/gtest.h"
#include "script/cc_common.h"
#include "script/runtimescript.h"
#include "script/script_runtime.h"
#include "script/scriptexecutor.h"
#include "script2/cs_compiler.h"

using namespace AGS::Engine;

extern std::unique_ptr<ScriptExecutor> scriptExecutor; // in script_vm_stubs.cpp

TEST(ScriptVM, ReturnValue) {
    AGS::MessageHandler mh;
    std::unique_ptr<ccScript> compiled(ccCompileText2(
        "int Test() { return 2 + 3; }", "ReturnValue", SCOPT_EXPORTALL | SCOPT_LINENUMBERS, mh));
    ASSERT_TRUE(compiled != nullptr) << mh.GetError().Message;

    std::unique_ptr<RuntimeScript> script = RuntimeScript::Create(compiled.get());
    ASSERT_TRUE(script != nullptr) << cc_get_error().ErrorString.GetCStr();
    script->RegisterExports(simp);
    ASSERT_TRUE(script->ResolveImports(simp)) << cc_get_error().ErrorString.GetCStr();

    scriptExecutor.reset(new ScriptExecutor());
    ScriptThread thread("Test");
    ASSERT_EQ(scriptExecutor->Run(&thread, script.get(), "Test", nullptr, 0), kScExecErr_None)
        << cc_get_error().ErrorString.GetCStr();
    ASSERT_EQ(scriptExecutor->GetReturnValue(), 5);

    scriptExecutor.reset();
    script->UnRegisterExports(simp);
}
