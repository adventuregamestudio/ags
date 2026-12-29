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
// Script VM tests: strings, dynamic arrays and managed structs.
//
//=============================================================================
#include "script_vm_test_lib.h"
#include "ac/dynobj/cc_dynamicarray.h"
#include "ac/dynobj/dynobj_manager.h"
#include "ac/dynobj/scriptstring.h"
#include "ac/dynobj/scriptuserobject.h"
#include "script/script_api.h"
#include "util/memory_compat.h"
#include "util/memorystream.h"

using namespace AGS::Common;
using namespace AGS::Engine;

extern ScriptString myScriptStringImpl;

static int CountObjects(const char *type)
{
    int count = 0;
    ccTraverseManagedObjects(type, [&count](int, IScriptObject*) { count++; });
    return count;
}

// Counts managed structs; lets script do this before the garbage collection,
// which may only run after the script has finished
static int HostCountStructs() { return CountObjects(ScriptUserObject::TypeName); }
static RuntimeScriptValue Sc_HostCountStructs(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_INT(HostCountStructs);
}

// Saving the objects always does garbage collection first
static std::vector<uint8_t> SaveObjects()
{
    std::vector<uint8_t> buffer;
    Stream out(std::make_unique<VectorStream>(buffer, kStream_Write));
    ccSerializeAllObjects(&out);
    return buffer;
}

static const char *StringHeader =
    "internalstring autoptr builtin managed struct String { int filler; };\n";

TEST_F(ScriptVMTest, Strings) {
    ASSERT_TRUE(CompileAndLink(std::string(StringHeader) + R"(
        String global;
        void Set() { global = "abc"; }
        int IsNull() { return global == null; }
        int IsAbc() { String s = "abc"; return global == s; }
        int IsNotAbd() { return global != "abd"; }
        void Clear() { global = null; }
    )"));
    EXPECT_EQ(RunAndGetResult("IsNull"), 1);
    RunAndGetResult("Set");
    EXPECT_EQ(RunAndGetResult("IsNull"), 0);
    EXPECT_EQ(RunAndGetResult("IsAbc"), 1);
    EXPECT_EQ(RunAndGetResult("IsNotAbd"), 1);
    EXPECT_EQ(CountObjects("String"), 1);
    RunAndGetResult("Clear");
    EXPECT_EQ(CountObjects("String"), 0);
}

TEST_F(ScriptVMTest, DynamicArrays) {
    ASSERT_TRUE(CompileAndLink(R"(
        int Sum(int n) {
            int arr[] = new int[n];
            int sum = arr[n - 1];
            for (int i = 0; i < arr.Length; i++) arr[i] = i;
            for (int i = 0; i < arr.Length; i++) sum += arr[i];
            return sum;
        }
        int Shorts() { short arr[] = new short[3]; arr[1] = -7; return arr[0] + arr[1] + arr[2]; }
        int[] Make(int n) { int arr[] = new int[n]; arr[0] = n; return arr; }
        int Returned() { int a[] = Make(3); int b[] = a; b[0] += 1; return a[0]; }
    )"));
    EXPECT_EQ(RunAndGetResult("Sum", { 5 }), 10);
    EXPECT_EQ(RunAndGetResult("Shorts"), -7);
    EXPECT_EQ(RunAndGetResult("Returned"), 4);
    EXPECT_EQ(CountObjects(CCDynamicArray::TypeName), 0);
}

TEST_F(ScriptVMTest, ManagedStructs) {
    ASSERT_TRUE(CompileAndLink(R"(
        managed struct Node { int Value; Node *Next; int Sum(); };
        int Node::Sum() { if (this.Next == null) return this.Value; return this.Value + this.Next.Sum(); }
        Node *list;
        void Add(int value) { Node *n = new Node; n.Value = value; n.Next = list; list = n; }
        int Sum() { return list.Sum(); }
        void RemoveFirst() { list = list.Next; }
        void Clear() { list = null; }
    )"));
    RunAndGetResult("Add", { 1 });
    RunAndGetResult("Add", { 10 });
    RunAndGetResult("Add", { 100 });
    EXPECT_EQ(RunAndGetResult("Sum"), 111);
    EXPECT_EQ(HostCountStructs(), 3);
    RunAndGetResult("RemoveFirst");
    EXPECT_EQ(RunAndGetResult("Sum"), 11);
    EXPECT_EQ(HostCountStructs(), 2);
    RunAndGetResult("Clear");
    // Objects referenced by a disposed object are not removed until garbage collection
    EXPECT_EQ(HostCountStructs(), 1);
    SaveObjects();
    EXPECT_EQ(HostCountStructs(), 0);
}

TEST_F(ScriptVMTest, ArrayOfManagedStructs) {
    ASSERT_TRUE(CompileAndLink(R"(
        managed struct Item { int Value; };
        Item *items[];
        int Make(int n) {
            items = new Item[n];
            int nulls = items[0] == null;
            for (int i = 0; i < n; i++) { items[i] = new Item; items[i].Value = i; }
            return nulls * 100 + items[n - 1].Value;
        }
        void Clear() { items = null; }
    )"));
    EXPECT_EQ(RunAndGetResult("Make", { 4 }), 103);
    EXPECT_EQ(HostCountStructs(), 4);
    RunAndGetResult("Clear");
    EXPECT_EQ(CountObjects(CCDynamicArray::TypeName), 0);
    SaveObjects(); // removes the array's elements
    EXPECT_EQ(HostCountStructs(), 0);
}

TEST_F(ScriptVMTest, GarbageCollection) {
    ccAddExternalStaticFunction("HostCountStructs", Sc_HostCountStructs);
    ASSERT_TRUE(CompileAndLink(R"(
        import int HostCountStructs();
        managed struct Node { int Value; Node *Other; };
        Node *kept;
        Node *MakePair(int value) {
            Node *a = new Node; Node *b = new Node;
            a.Value = value; b.Value = value; a.Other = b; b.Other = a;
            return a;
        }
        int Keep() { kept = MakePair(5); MakePair(6); return HostCountStructs(); }
        void MakeMany() { for (int i = 0; i < 1100; i++) { Node *n = new Node; } }
        int GetKept() { return kept.Other.Other.Value + kept.Other.Value; }
    )"));
    EXPECT_EQ(RunAndGetResult("Keep"), 4);
    RunAndGetResult("MakeMany"); // collection starts after more than 1024 objects were created
    // Unreachable pair is removed, reachable one is not
    EXPECT_EQ(HostCountStructs(), 2);
    EXPECT_EQ(RunAndGetResult("GetKept"), 10);
}

// The type is declared in a header shared by two scripts, which has its own section
static const char *VirtualHeader = R"(
"__NEWSCRIPTSTART_VirtualFunctions/header"
    managed struct Animal {
        int Age;
        import overridable int Legs();
        import int TwiceLegs();
    };
)";

TEST_F(ScriptVMTest, VirtualFunctions) {
    ASSERT_TRUE(CompileScript("base", std::string(VirtualHeader) + R"(
"__NEWSCRIPTSTART_VirtualFunctions/base"
        int Animal::Legs() { return 1; }
        int Animal::TwiceLegs() { return this.Legs() * 2; }
    )"));
    ASSERT_TRUE(CompileScript("main", std::string(VirtualHeader) + R"(
"__NEWSCRIPTSTART_VirtualFunctions/main"
        managed struct Dog extends Animal { import override int Legs(); };
        managed struct Puppy extends Dog { int Size; };
        int Dog::Legs() { return 4; }
        int Test(int kind) {
            Animal *a;
            if (kind == 0) a = new Animal;
            if (kind == 1) a = new Dog;
            if (kind == 2) a = new Puppy;
            return a.Legs() * 10 + a.TwiceLegs();
        }
    )"));
    ASSERT_TRUE(LinkScripts());
    EXPECT_EQ(RunAndGetResult("Test", { 0 }), 12);
    EXPECT_EQ(RunAndGetResult("Test", { 1 }), 48);
    EXPECT_EQ(RunAndGetResult("Test", { 2 }), 48);
}

TEST_F(ScriptVMTest, DynamicCast) {
    ASSERT_TRUE(CompileAndLink(R"(
        managed struct Base { int A; };
        managed struct Child extends Base { int B; };
        int Test(int child) {
            Base *b;
            if (child) b = new Child; else b = new Base;
            Child *c = b as Child;
            if (c == null) return 0;
            c.B = 5;
            return c.B;
        }
    )"));
    EXPECT_EQ(RunAndGetResult("Test", { 1 }), 5);
    EXPECT_EQ(RunAndGetResult("Test", { 0 }), 0);
}

//
// Writing and reading the managed objects, as done by the game saves
//

struct ObjectReader final : ICCObjectCollectionReader
{
    void Unserialize(int32_t handle, const char *type, const char *data, int data_size) override
    {
        Stream in(std::make_unique<MemoryStream>(reinterpret_cast<const uint8_t*>(data), data_size));
        AGSCCDynamicObject *manager = nullptr;
        if (strcmp(type, CCDynamicArray::TypeName) == 0)
            manager = &globalDynamicArray;
        else if (strcmp(type, ScriptUserObject::TypeName) == 0)
            manager = &globalDynamicStruct;
        else if (strcmp(type, "String") == 0)
            manager = &myScriptStringImpl;
        ASSERT_TRUE(manager != nullptr) << type;
        manager->Unserialize(handle, &in, data_size);
    }
};

TEST_F(ScriptVMTest, SaveAndRestoreObjects) {
    ASSERT_TRUE(CompileAndLink(std::string(StringHeader) + R"(
        managed struct Node { int Value; Node *Next; String Name; int Data[]; };
        Node *list;
        void Make() {
            list = new Node; list.Value = 1; list.Name = "first";
            list.Next = new Node; list.Next.Value = 20; list.Next.Name = "second";
            list.Next.Next = list;
            list.Data = new int[3]; list.Data[2] = 300;
        }
        int Check() {
            if (list.Name != "first" || list.Next.Name != "second" || list.Next.Data != null) return -1;
            return list.Next.Next.Value + list.Next.Value + list.Data[2] + list.Data.Length * 1000;
        }
        void Clear() { list.Next.Next = null; list = null; }
    )"));
    RunAndGetResult("Make");
    ASSERT_EQ(RunAndGetResult("Check"), 3321);

    std::vector<uint8_t> buffer = SaveObjects();
    ccUnregisterAllObjects();
    ASSERT_EQ(HostCountStructs(), 0);

    ObjectReader reader;
    {
        Stream in(std::make_unique<VectorStream>(buffer));
        ASSERT_EQ(ccUnserializeAllObjects(&in, &reader), 0);
    }
    // Script variables contain object handles, and these must stay valid
    EXPECT_EQ(HostCountStructs(), 2);
    EXPECT_EQ(RunAndGetResult("Check"), 3321);
    // Reference counts are restored too
    RunAndGetResult("Clear");
    SaveObjects();
    EXPECT_EQ(HostCountStructs(), 0);
    EXPECT_EQ(CountObjects("String"), 0);
    EXPECT_EQ(CountObjects(CCDynamicArray::TypeName), 0);
}
