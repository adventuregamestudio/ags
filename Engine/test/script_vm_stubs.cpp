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
// Replacements of the engine functions that the script VM calls, for the test
// program that compiles the VM sources without the rest of the engine.
//
//=============================================================================
#include <memory>
#include "ac/sys_events.h"
#include "ac/dynobj/scriptshader.h"
#include "debug/debug_log.h"
#include "script/cc_common.h"
#include "script/scriptexecutor.h"

using namespace AGS::Common;
using namespace AGS::Engine;

std::unique_ptr<ScriptExecutor> scriptExecutor;

String cc_format_error(const String &message)
{
    return message;
}

String cc_get_callstack(int max_lines)
{
    if (scriptExecutor && max_lines > 0)
        return scriptExecutor->FormatCallStack(max_lines);
    return {};
}

void debug_script_event(MessageType /*mt*/, const String & /*msg*/)
{
    // do nothing
}

void sys_evt_process_pending()
{
    // do nothing
}

void ScriptShaderProgram::ResetFreeIndexes()
{
    // do nothing
}
