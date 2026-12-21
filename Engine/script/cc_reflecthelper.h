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
// Helper classes for easier working with the runtime reflection (RTTI etc).
//
// FIXME: RTTIHelper is not a suitable name, as it makes it seem like an
// auxiliary utility, but in reality this is an essential component,
// no RTTI-based feature will work without it (proper GC, virtual tables).
// TODO: frankly, we just need a proper runtime Type class, with both
// constant type info loaded from RTTI, and any additional generated data
// and methods for easier/faster use.
//
//=============================================================================
#ifndef __AGS_EE_SCRIPT__REFLECTHELPER_H
#define __AGS_EE_SCRIPT__REFLECTHELPER_H

#include <set>
#include "script/cc_reflect.h"
#include "script/runtimescriptvalue.h"
#include "script/systemimports.h"

namespace AGS
{
namespace Engine
{

class RTTIHelper
{
public:
    using String = AGS::Common::String;

    // Helper struct for referencing a range of type's fields
    struct TypeFieldsRef
    {
        uint32_t field_num = 0u; // number of fields, if any
        uint32_t field_index = 0u; // first field index in the fields table
    };

    // Generate data based on full RTTI; this overwrites whole data
    // WARNING: assumes RTTI has sequential type ids (joint RTTI); FIXME: enforce this?
    // FIXME: allow to skip existing non-GENERATED types
    void Generate(const RTTI &rtti, SystemImports &simp, const std::vector<const RuntimeScript*> *scripts);

    // Returns a range of managed offsets (as a pair of [begin;end) iterators),
    // containing a list of managed fields offsets for the given type
    std::pair<std::vector<uint32_t>::const_iterator, std::vector<uint32_t>::const_iterator>
        GetManagedOffsetsForType(uint32_t type_id) const;
    // Returns a virtual table containing script import indexes for the given global type
    const std::vector<uint32_t> &
        GetVirtualTableForType(uint32_t type_id) const;

private:
    void ResolveVirtualTable(const RTTI::Type &ti, std::vector<uint32_t> &vt, SystemImports &simp,
        const std::vector<const RuntimeScript*> *scripts, std::set<AGS::Common::String> &virt_imports);

    std::unordered_map<String, const RuntimeScript*> _locationToScript;

    // Quick-reference for the managed pointer fields in types
    std::vector<TypeFieldsRef> _managedFieldsRef;
    std::vector<uint32_t> _managedOffsets; // includes nested regular structs!

    // Virtual function tables contain script import indexes, per global type
    std::unordered_map<uint32_t, std::vector<uint32_t>> _virtualTables;
    // Record script imports generated when resolving virtual tables
    std::set<String> _virtImports;
    std::vector<uint32_t> _dummyVT; // something to return if asked for a wrong one
};

}
}

#endif // __AGS_EE_SCRIPT__REFLECTHELPER_H
