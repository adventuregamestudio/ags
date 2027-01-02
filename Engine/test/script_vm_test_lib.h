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
// Test fixture that compiles AGS scripts and runs them in the script executor.
//
//=============================================================================
#ifndef __AGS_EE_TEST__SCRIPTVMTESTLIB_H
#define __AGS_EE_TEST__SCRIPTVMTESTLIB_H

#include <memory>
#include <string>
#include <vector>
#include "gtest/gtest.h"
#include "script/cc_common.h"
#include "script/runtimescript.h"
#include "script/script_runtime.h"
#include "script/scriptexecutor.h"

// The executor used by the script VM; defined in script_vm_stubs.cpp
extern std::unique_ptr<AGS::Engine::ScriptExecutor> scriptExecutor;

class ScriptVMTest : public ::testing::Test
{
protected:
    void SetUp() override;
    void TearDown() override;

    // Compiles a script and adds it to the program.
    // The script's full name is prefixed with the name of the running test:
    // the joint RTTI is never reset, and identifies types by script and type name.
    // The source is not preprocessed, and so cannot have comments or macros.
    ::testing::AssertionResult CompileScript(const std::string &name, const std::string &source);
    // Links all the added scripts together, and with the registered functions
    ::testing::AssertionResult LinkScripts();
    // Compiles and links a program of a single script
    ::testing::AssertionResult CompileAndLink(const std::string &source);
    // Runs a function from the first script that has it; the result is in
    // scriptExecutor->GetReturnValue(), and error is in cc_get_error()
    AGS::Engine::ScriptExecError RunFunction(const char *func_name,
        const std::vector<RuntimeScriptValue> &params = {});
    // Runs a function, expecting no errors, and returns its result
    int RunAndGetResult(const char *func_name, const std::vector<RuntimeScriptValue> &params = {});
    // Runs a function, expecting a script error with the given text in its message
    ::testing::AssertionResult RunFailsWithError(const char *func_name,
        const std::vector<RuntimeScriptValue> &params, const char *error_text);

    std::vector<std::unique_ptr<AGS::Engine::RuntimeScript>> _scripts;
    AGS::Engine::ScriptThread _thread;
};

#endif // __AGS_EE_TEST__SCRIPTVMTESTLIB_H
