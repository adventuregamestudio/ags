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
#include <stdio.h>
#include <stdlib.h>
#include <cstring>

#include "cs_compiler.h"
#include "cc_compiledscript.h"
#include "cc_symboltable.h"

#include "script/cc_common.h"
#include "script/cc_internal.h"

#include "cs_parser.h"
#include "util/string_compat.h"


void ccGetExtensions2(std::vector<std::string> &exts)
{
    // A generic "AGS 4.0" extension, for easier detection
    // of a new compiler. Feel free to add more, specifying each
    // new added feature individually.
    exts.push_back("AGS4");
    // Managed ptr in managed structs
    exts.push_back("NESTEDPOINTERS");
    // DynamicArray.Length pseudo-property
    exts.push_back("DYNARRAY_LENGTH");
    // Compile-time check of the string formatting
    exts.push_back("FORMATCHECK");
    // Implicit parent type for all the managed types
    exts.push_back("MANAGEDBASE");
    // Virtual functions in managed types
    exts.push_back("VIRTUALFUNC");
}

// Convert VartypeFlags to RTTI::TypeFlags
inline uint32_t VartypeFlagsToRTTIType(const VartypeType vtt, const VartypeFlags &vtf_flag)
{
    return 0u
        | RTTI::kType_Managed * (vtf_flag[VTF::kManaged] || vtt == VTT::kDynpointer || vtt == VTT::kDynarray)
        | RTTI::kType_Struct * (vtf_flag[VTF::kStruct])
        | RTTI::kType_Array * (vtt == VTT::kArray || vtt == VTT::kDynarray);
}

// Convert VartypeType to RTTI::FieldFlags
inline uint32_t VartypeToRTTIField(VartypeType vtt)
{
    return 0u
        | RTTI::kField_ManagedPtr * (vtt == VTT::kDynpointer || vtt == VTT::kDynarray)
        | RTTI::kField_Array * (vtt == VTT::kArray || vtt == VTT::kDynarray);
}

static uint32_t GetLocationID(const SymbolTableEntry &ste, const SectionList &seclist,
    const std::vector<std::string> &modules, const size_t &loc_module_offset)
{
    uint32_t section_id = (ste.Declared < INT_MAX) ? seclist.GetSectionIdAt(ste.Declared) : 0u;
    return (modules[section_id].empty()) ? section_id : section_id + loc_module_offset;
}

// Compiles RTTI table for the given script.
static std::unique_ptr<RTTI> ccCompileRTTI(const SymbolTable &symt, const SectionList &seclist)
{
    RTTIBuilder rtb;
    std::string buf; // for constructing names

    // Add sections as locations
    // NOTE: we must add even if section name is empty, in order to retain correct indexes
    const auto &sections = seclist.GetSections();
    for (size_t l = 0; l < sections.size(); ++l)
    {
        rtb.AddLocation(sections[l], l, 0u);
    }
    // Add module names as locations (if available)
    const auto &modules = seclist.GetModuleNames();
    for (size_t m = 0u, l = sections.size(); m < modules.size(); ++m, ++l)
    {
        rtb.AddLocation(modules[m], l, 0u);
    }

    const size_t loc_module_offset = sections.size();

    // Add "no type" with id 0
    rtb.AddType("", 0u, 0u, 0u, 0u, 0u, 0u, 0u);
    // Scan through all the symbols and save type infos,
    // and gather preliminary data on type fields and strings
    for (size_t t = 0; t < symt.entries.size(); t++)
    {
        const SymbolTableEntry &ste = symt.entries[t];

        // Gather following types:
        // * atomic
        // * struct (regular and managed)
        // * dynamic array derived types, in case there are jagged arrays
        if (ste.VartypeD && ((ste.VartypeD->Type == VartypeType::kAtomic) || (ste.VartypeD->Type == VartypeType::kDynarray)))
        {
            uint32_t loc_id = GetLocationID(ste, seclist, modules, loc_module_offset);
            uint32_t flags = VartypeFlagsToRTTIType(ste.VartypeD->Type, ste.VartypeD->Flags);

            // When getting base id, skip the first met dynamic pointer type
            uint32_t base_id = symt.GetBaseVartypeIfDynptr(ste.VartypeD->BaseVartype);
            uint32_t dim_num = ste.VartypeD->Dims.size();
            rtb.AddType(ste.Name, t, loc_id, base_id, ste.VartypeD->Parent, flags, ste.VartypeD->Size, dim_num);
        }
        // Detect a struct's mem field (not function or attribute, etc)
        else if (ste.ComponentD && ste.VariableD)
        {
            buf = ste.Name.substr(ste.Name.rfind(":") + 1);
            const auto &field_type = symt.entries[ste.VariableD->Vartype];
            uint32_t flags = VartypeToRTTIField(field_type.VartypeD->Type);
            uint32_t num_elems = 0u;
            for (const auto sz : field_type.VartypeD->Dims)
                num_elems += sz; // CHECKME if correct
            rtb.AddField(ste.ComponentD->Parent, buf, ste.ComponentD->Offset,
                symt.GetFirstBaseVartype(ste.VariableD->Vartype), flags, num_elems);
        }
        // Detect a struct's virtual function
        else if (ste.ComponentD && ste.FunctionD)
        {
            // Register virtual functions. Location id is saved only if we know where
            // the body is located, as this is what we need, not the location of 'import' declaration.
            // NOTE: if we ever support function overloading, then we will have to
            // register virtual functions by their fully mangled names, to match import names precisely
            // (i.e. "funcname^numparams^args...")
            if (ste.FunctionD->VirtualIndex >= 0)
            {
                buf = ste.Name.substr(ste.Name.rfind(":") + 1);
                uint32_t loc_id = ste.FunctionD->HasBody
                    ? GetLocationID(ste, seclist, modules, loc_module_offset) : 0u;
                rtb.AddVirtualFunction(ste.ComponentD->Parent, ste.FunctionD->VirtualIndex, buf, loc_id);
            }
        }
    }

    return std::unique_ptr<RTTI>(
        new RTTI(std::move(rtb.Finalize())));
}

static void ccCompileDataTOC(ScriptTOCBuilder &tocb,
    const SymbolTable &symt, const std::vector<SymbolTableEntry> &entries, const SectionList &seclist,
    const RTTI *rtti)
{
    for (size_t t = 0; t < entries.size(); t++)
    {
        const SymbolTableEntry &ste = entries[t];

        // Add global variables, local variables and function parameters
        // NOTE: we add imported variables, because we need to know their declared  types when
        // using TOC for debugging purposes. Actual addresses must be resolved at linking stage.
        // TODO: consider alternate solutions to avoid cluttering each script's TOC with
        // generated game objects. If a better way found, then imported vars may be easily excluded
        // from here without breaking TOC serialization format.
        if (ste.VariableD && !ste.ComponentD)
        {
            ScriptTOC::Variable var;
            const auto &field_type = symt.entries[ste.VariableD->Vartype];
            if (!field_type.VartypeD)
                continue; // probably a special "variable" like "this"

            uint32_t f_typeid = symt.GetFirstBaseVartype(ste.VariableD->Vartype);
            uint32_t f_flags = VartypeToRTTIField(field_type.VartypeD->Type);
            uint32_t num_elems = 0u;
            for (const auto sz : field_type.VartypeD->Dims)
                num_elems += sz; // CHECKME if correct

            uint32_t section_id = 0u;
            if (ste.Declared < INT_MAX)
                section_id = seclist.GetSectionIdAt(ste.Declared);

            // Global variable
            if (ste.Scope == 0u)
            {
                uint32_t v_flags = 0u;
                if (ste.VariableD->TypeQualifiers[TQ::kImport])
                    v_flags |= ScriptTOC::kVariable_Import;
                tocb.AddGlobalVar(ste.Name, section_id, ste.VariableD->Offset,
                    v_flags, f_typeid, f_flags, num_elems);
            }
            // Scoped variable: local or parameter
            else
            {
                uint32_t v_flags = ScriptTOC::kVariable_Local;
                if (ste.Scope == SymbolTableConstant::kParameterScope)
                    v_flags |= ScriptTOC::kVariable_Parameter;
                tocb.AddLocalVar(ste.Name, section_id, ste.VariableD->Offset,
                    ste.LifeScope.first, ste.LifeScope.second,
                    v_flags, f_typeid, f_flags, num_elems);
            }
        }

        // Add functions
        // NOTE: we skip imported functions, as these are not useful in TOC at the moment;
        // but if a need arises, we may easily add these as well.
        if (ste.FunctionD && !ste.FunctionD->TypeQualifiers[TQ::kImport])
        {
            uint32_t func_flags = 0u;
            if (ste.FunctionD->IsVariadic)
                func_flags |= ScriptTOC::kFunction_Variadic;

            const auto &ret_param = ste.FunctionD->Parameters[0];
            const auto &field_type = symt.entries[ret_param.Vartype];
            uint32_t rval_type = symt.GetFirstBaseVartype(ret_param.Vartype);
            uint32_t rval_flags = VartypeToRTTIField(field_type.VartypeD->Type);

            uint32_t section_id = 0u;
            if (ste.Declared < INT_MAX)
                section_id = seclist.GetSectionIdAt(ste.Declared);

            const uint32_t func_id =
                tocb.AddFunction(ste.Name, section_id, ste.LifeScope.first, ste.LifeScope.second,
                    func_flags, rval_type, rval_flags);

            // Add function parameters
            for (size_t i = 1; i < ste.FunctionD->Parameters.size(); ++i)
            {
                const auto &param = ste.FunctionD->Parameters[i];
                const auto &field_type = symt.entries[param.Vartype];
                uint32_t param_type = symt.GetFirstBaseVartype(param.Vartype);
                uint32_t param_flags = VartypeToRTTIField(field_type.VartypeD->Type);
                std::string param_name = symt.entries[param.Name].Name;
                tocb.AddFunctionParam(func_id, param_name, 0u /* TODO: param offset? */,
                    param_type, param_flags);
            }
        }
    }
}

static std::unique_ptr<ScriptTOC> ccCompileDataTOC(const SymbolTable &symt, const SectionList &seclist, const RTTI *rtti)
{
    ScriptTOCBuilder tocb;

    ccCompileDataTOC(tocb, symt, symt.entries, seclist, rtti);
    ccCompileDataTOC(tocb, symt, symt.localEntries, seclist, rtti);

    return std::unique_ptr<ScriptTOC>(
        new ScriptTOC(std::move(tocb.Finalize(rtti))));
}

ccScript *ccCompileText2(std::string const &script, std::string const &scriptName, uint64_t const options, MessageHandler &mh)
{
    ccCompiledScript *compiled_script =
        new ccCompiledScript(FlagIsSet(options, SCOPT_LINENUMBERS));
    SymbolTable symt; // for gathering rtti
    SectionList seclist;

    compiled_script->StartNewSection(scriptName.empty() ? scriptName : "Unnamed script");
    cc_compile(script, options, *compiled_script, symt, seclist, mh);
    if (mh.HasError())
    {
        delete compiled_script; // Note: delete calls the destructor
        return NULL;
    }

    // Construct RTTI
    if (FlagIsSet(options, SCOPT_RTTI))
    {
        compiled_script->rtti = ccCompileRTTI(symt, seclist);
    }

    if (FlagIsSet(options, SCOPT_SCRIPT_TOC))
    {
        compiled_script->sctoc = ccCompileDataTOC(symt, seclist, compiled_script->rtti.get());
    }

    compiled_script->FreeExtra();
    return compiled_script;
}
