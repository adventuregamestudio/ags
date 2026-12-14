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
#include <string>

#include "gtest/gtest.h"

#include "script/cc_common.h"

#include "script2/cc_symboltable.h"
#include "script2/cc_internallist.h"
#include "script2/cs_parser.h"
#include "script2/cs_scanner.h"

#include "cc_parser_test_lib.h"


// The vars defined here are provided in each test that is in category "Compile1"
class Compile1 : public ::testing::Test
{
public:
    FlagSet const kNoOptions = 0u;

protected:
    ccCompiledScript scrip = AGS::ccCompiledScript(); // Note: calls Init();
    MessageHandler mh;

    Compile1()
    {
        // Note: Don't use 'ccSetOption()', 'ccResetOptions()' etc.
        // googletests are often called in parallel, and these clobber each other
    }
};


TEST_F(Compile1, Sections) {

    // Errors in globalscript must be reported for globalscript
    // "__NEWSCRIPTSTART..." begins a line #0,
    // so the error must be reported on line 3.

    char const *inpl = "\
        \"__NEWSCRIPTSTART_globalscript.ash\"   \n\
        int main()                              \n\
        {                                       \n\
            return 2 < 1 ? ;                    \n\
                    break;                      \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_EQ(3, err_line);
    ASSERT_STREQ("globalscript.ash", mh.GetError().Section.c_str());
}

TEST_F(Compile1, Autoptr) {

    // String is autoptr so should not print as "String *"

    char const *inpl = "\
        managed autoptr builtin struct String   \n\
        {};                                     \n\
        int main()                              \n\
        {                                       \n\
            String var = 15;                    \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    ASSERT_EQ(std::string::npos, err_msg.find("String *"));
}

TEST_F(Compile1, BinaryNot)
{

    // '!' can't be binary

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int Var = 15 ! 2;                   \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("inary or postfix op"));
}

TEST_F(Compile1, UnaryDivideBy) {

    // '/' can't be unary

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int Var = (/ 2);                    \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("refix operator"));
}

TEST_F(Compile1, UnaryPlus) {

    // '/' can't be unary

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return +42;                         \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, FloatInt1) {

    // Can't mix float and int

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int Var = 4 / 2.0;                  \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'/'"));
}

TEST_F(Compile1, FloatInt2) {

    // Can't negate float

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int Var = !2.0;                     \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("convert"));
}

TEST_F(Compile1, StringInt1) {

    // Can't mix string and int

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int Var = (\"Holzschuh\" == 2);     \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("compare"));
}

TEST_F(Compile1, ExpressionVoid) {

    // Can't mix void

    char const *inpl = "\
        import void Func();                     \n\
        int main()                              \n\
        {                                       \n\
            int Var = 1 + Func() * 3;           \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("convert"));
}

TEST_F(Compile1, ExpressionLoneUnary1) {

    // Unary -, nothing following

    char const *inpl = "\
        import void Func();                     \n\
        int main()                              \n\
        {                                       \n\
            int Var;                            \n\
            Var = -;                            \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("xpected a term"));
}

TEST_F(Compile1, ExpressionLoneUnary2) {

    // Unary ~, nothing following

    char const *inpl = "\
        import void Func();                     \n\
        int main()                              \n\
        {                                       \n\
            int Var;                            \n\
            Var = ~;                            \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("xpected a term"));
}

TEST_F(Compile1, ExpressionBinaryWithoutRHS) {

    // Binary %, nothing following

    char const *inpl = "\
        import void Func();                     \n\
        int main()                              \n\
        {                                       \n\
            int Var;                            \n\
            Var = 5 %;                          \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("ollowing"));
}

TEST_F(Compile1, LocalTypes1)
{
    char const *inpl = "\
        void Test1()            \n\
        {                       \n\
            struct MyStruct     \n\
            {                   \n\
                int a;          \n\
            };                  \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("struct type"));
}

TEST_F(Compile1, LocalTypes2)
{
    char const *inpl = "\
        void Test1()            \n\
        {                       \n\
            enum Foo            \n\
            {                   \n\
                a,              \n\
            };                  \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("enum type"));
}

TEST_F(Compile1, StaticArrayIndex1) {

    // Constant array index, is out ouf bounds

    char const *inpl = "\
        enum E                          \n\
        {                               \n\
            MinusFive = -5,             \n\
        };                              \n\
        int main()                      \n\
        {                               \n\
            int Var[5];                 \n\
            Var[-MinusFive];            \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("oo high"));
}

TEST_F(Compile1, StaticArrayIndex2) {

    // Constant array index, is out ouf bounds

    char const *inpl = "\
        enum E                          \n\
        {                               \n\
            MinusFive = -5,             \n\
        };                              \n\
        int main()                      \n\
        {                               \n\
            int Var[5];                 \n\
            Var[MinusFive];             \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("oo low"));
}

TEST_F(Compile1, ExpressionArray1) {

    // Can't mix void

    char const *inpl = "\
        import void Func();                     \n\
        int main()                              \n\
        {                                       \n\
            int Var[8];                         \n\
            Var++;                              \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("convert"));
}

TEST_F(Compile1, FuncTypeClash1) {

    // Can't use func here except in a func call

    char const *inpl = "\
        int Func()                              \n\
        {                                       \n\
        }                                       \n\
                                                \n\
        int main()                              \n\
        {                                       \n\
            int Var = Func;                     \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'('"));
}

TEST_F(Compile1, FloatOutOfBounds) {

    // Too small

    char const *inpl = "\
        int Func()                              \n\
        {                                       \n\
        }                                       \n\
                                                \n\
        int main()                              \n\
        {                                       \n\
            int Var = -77E7777;                 \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("ut of bounds"));
}

TEST_F(Compile1, DoWhileSemicolon) {

    // ';' missing

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int I = 1;                          \n\
            do {                                \n\
                I *= 2;                         \n\
            } while (I < 10)                    \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("';'"));
}

TEST_F(Compile1, ExtenderExtender1) {

    // No extending a struct with a compound function

    char const *inpl = "\
        struct Struct1                      \n\
        {                                   \n\
            void Func();                    \n\
        };                                  \n\
        struct Struct2                      \n\
        {                                   \n\
        };                                  \n\
        void Struct1::Func(static Struct2)  \n\
        {                                   \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'::'"));
}

TEST_F(Compile1, ExtenderExtender2) {

    // No extending a struct with a compound function

    char const *inpl = "\
        struct Struct1                      \n\
        {                                   \n\
        };                                  \n\
        struct Struct2                      \n\
        {                                   \n\
            void Struct1::Func(short i);    \n\
        };                                  \n\
    ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'::'"));
}

TEST_F(Compile1, NonManagedStructParameter) {

    // Can't pass a non-managed struct as a function parameter

    char const *inpl = "\
        struct Struct                           \n\
        {                                       \n\
        };                                      \n\
        int Func(Struct S)                      \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("non-managed"));
}

TEST_F(Compile1, StrangeParameterName) {

    // Can't use keyword as parameter name

    char const *inpl = "\
        void Func(int while)                    \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("while"));
}

TEST_F(Compile1, DoubleParameterName) {

    // Can't use parameter name twice

    char const *inpl = "\
        void Func(int PI, float PI)             \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("PI"));
}

TEST_F(Compile1, FuncParamDefaults1) {

    // Either give no defaults or give them all

    char const *inpl = "\
        void Func(int i = 5, float j = 6.0);    \n\
        void Func(int i = 5, float j)           \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#2"));
}

TEST_F(Compile1, FuncParamDefaults2) {

    // All parameters that follow a default parameter must have a default

    char const *inpl = "\
        import void Func(int i = 5, float j);   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#2"));
}

TEST_F(Compile1, FuncParamDefaults3) {

    // Can't give a parameter a default here, not a default there

    char const *inpl = "\
        void Func(int i, float j);          \n\
        void Func(int i, float j = 6.0)     \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#2"));
}

TEST_F(Compile1, FuncParamDefaults4) {

    // Can't give a parameter differing defaults

    char const *inpl = "\
        void Func(float J = -6.0);              \n\
        void Func(float J = 6.0)                \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#1"));
}

TEST_F(Compile1, FuncParamNumber1) {

    // Differing number of parameters

    char const *inpl = "\
        void Func(int, float);                  \n\
        void Func(int I, float J, short K)      \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("parameters"));
}

TEST_F(Compile1, FuncParamNumber2) {

    // Instantiation has number of parameters than is different from declaration

    char const *inpl = "\
        struct Test                                         \n\
        {                                                   \n\
            import void Func(int a, int b, int c, int d);   \n\
        };                                                  \n\
                                                            \n\
        void Test::Func(int a)                              \n\
        {                                                   \n\
        }                                                   \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, FuncVariadicCollision) {

    // Variadic / non-variadic

    char const *inpl = "\
        void Func(int, float, short, ...);      \n\
        void Func(int I, float J, short K)      \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("additional"));
}

TEST_F(Compile1, FuncReturnVartypes) {

    // Return vartypes

    char const *inpl = "\
        int Func(int, float, short);            \n\
        short Func(int I, float J, short K)     \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("eturn"));
}

TEST_F(Compile1, FuncReturnStruct1) {

    // Return vartype must be managed when it is a struct

    char const *inpl = "\
        struct Struct {  };                     \n\
        Struct Func()                           \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("managed"));
}

TEST_F(Compile1, FuncReturnStruct2) {

    // Compiler will imply the '*'
    // but should be slightly unhappy about the missing return statement

    char const *inpl = "\
        managed struct Struct {  }; \n\
        Struct Func()               \n\
        {                           \n\
        }                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_LE(1u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, mh.GetMessages().at(0).Message.find("return"));
}

TEST_F(Compile1, FuncReturnStruct3) {

    // Compiler should be slightly unhappy about the missing return statement

    char const *inpl = "\
        managed struct Struct {  };             \n\
        Struct[] Func()                         \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_LE(1u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, mh.GetMessages().at(0).Message.find("return"));
}

TEST_F(Compile1, FuncNamed_ParamsInconsistent01) {

    // Can't use named args when the parameters are named inconsistently

    char const *inpl = "\
        import int Func(int Y, int X, ...); \n\
        int Func(int X, int Y, ...)         \n\
        {                                   \n\
            return Func(X: 5, Y: 7);        \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string const &errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("nconsisten"));
}

TEST_F(Compile1, FuncNamed_ParamsInconsistent02) {

    // Can use named args when the parameters aren't always named
    // (as long as the compiler knows all parameter names when it
    // processes the call)

    char const *inpl = "\
        int Func(int X, int Y)              \n\
        {                                   \n\
            return Func(Y: 5, X: 7);        \n\
        }                                   \n\
        import int Func(int, int Y);        \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string const &errmsg = mh.GetError().Message;
    ASSERT_STREQ("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
}

TEST_F(Compile1, FuncNamed_DoubleParams) {

    // Mustn't specify a parameter twice

    char const *inpl = "\
        int Func(int X, int Y)              \n\
        {                                   \n\
            return Func(Y: 5, X: 7, Y: 5);  \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string const &errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("'Y'"));
}

TEST_F(Compile1, FuncNamed_Sequence01) {

    // Can't use a mixture of named and sequence arguments

    char const *inpl = "\
        int Func(int X, int Y, ...)         \n\
        {                                   \n\
            return Func(X: 5, 7);           \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string const &errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("mix"));
}

TEST_F(Compile1, FuncNamed_Sequence02) {

    // Can't use a mixture of named and sequence arguments

    char const *inpl = "\
        int Func(int X, int Y, ...)         \n\
        {                                   \n\
            return Func(5, Y: 7);           \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string const &errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("mix"));
}

TEST_F(Compile1, FuncNamed_Missing) {

    // Must specify all non-optional parameters

    char const *inpl = "\
        int Func(int X, int Y, int Z=2)     \n\
        {                                   \n\
            return Func(X: 5, Z: 7);        \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("'Y'"));
    EXPECT_NE(std::string::npos, errmsg.find("ine 1"));
}

TEST_F(Compile1, FuncNamed_Unknown) {

    // Mustn't specify parameters that the function doesn't have

    char const *inpl = "\
        int Func(int X, int Z=2)            \n\
        {                                   \n\
            return Func(X: 5, Y: 7);        \n\
        }                                   \n\
        ";

    MessageHandler mh;
    int compile_result = cc_compile(inpl, 0u, scrip, mh);
    std::string errmsg = mh.GetError().Message;
    ASSERT_STRNE("Ok", (compile_result >= 0) ? "Ok" : errmsg.c_str());
    EXPECT_NE(std::string::npos, errmsg.find("'Y'"));
}

TEST_F(Compile1, FuncReturn1) {

    // Should detect that the 'I' define can't be reached
    // Should not warn about a missing return at end of function body.

    char const *inpl = "\
        import int Random(int); \n\
        float Func()            \n\
        {                       \n\
            if (Random(2))      \n\
                return 1.0;     \n\
            else                \n\
                return 2.0;     \n\
            int I = 0;          \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_LE(1u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, mh.GetMessages().at(0).Message.find("Code execution"));
}

TEST_F(Compile1, FuncReturn2) {

    // Should detect that the 'I' assignment can't be reached
    // Should warn about a missing return at end of function body.

    char const *inpl = "\
        import int Random(int); \n\
        float Func()            \n\
        {                       \n\
            int I = 9;          \n\
            if (Random(2))      \n\
            {                   \n\
                return 1.0;     \n\
                I = -9'999;     \n\
            }                   \n\
            else                \n\
                I = 0;          \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_LE(1u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, mh.GetMessages().at(0).Message.find("Code execution"));
}

TEST_F(Compile1, FuncDouble) {

    // No two equally-named functions with body

    char const *inpl = "\
        int Func()                              \n\
        {                                       \n\
        }                                       \n\
        void Func()                             \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("with body"));
}

TEST_F(Compile1, FuncProtected) {

    // Protected functions must be part of a struct

    char const *inpl = "\
        protected void Func(int I = 6)          \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("protected"));
}

TEST_F(Compile1, FuncNameClash1) {

    // Function name mustn't equal a variable name.

    char const *inpl = "\
        int Func;                               \n\
        void Func(int I = 6)                    \n\
        {                                       \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("declared as a function"));
}

TEST_F(Compile1, FuncDeclWrong1) {

    char const *inpl = "\
    managed struct Struct1          \n\
    {                               \n\
        float Payload1;             \n\
    };                              \n\
    managed struct Struct2          \n\
    {                               \n\
        char Payload2;              \n\
    };                              \n\
                                    \n\
    import int Func(Struct1 *S1, Struct2 *S2);  \n\
                                    \n\
    int Func(Struct2 *S1, Struct1 *S2)          \n\
    {                               \n\
        return 0;                   \n\
    }                               \n\
                                    \n\
    int main()                      \n\
    {                               \n\
        return 0;                   \n\
    }                               \n\
   ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    // Offer some leeway in the error message
    std::string res(err_msg);
    EXPECT_NE(std::string::npos, res.find("parameter"));
}

TEST_F(Compile1, FuncDeclWrong2) {


    char const *inpl = "\
    managed struct Struct1          \n\
    {                               \n\
        float Payload1;             \n\
    };                              \n\
    managed struct Struct2          \n\
    {                               \n\
        char Payload2;              \n\
    };                              \n\
                                    \n\
    int main()                      \n\
    {                               \n\
        return 0;                   \n\
    }                               \n\
                                    \n\
    int Func(Struct2 *S1, Struct1 *S2)  \n\
    {                               \n\
        return 0;                   \n\
    }                               \n\
                                    \n\
    int Func(Struct1 *S1, Struct2 *S2);  \n\
   ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    // Offer some leeway in the error message
    std::string res(err_msg);
    EXPECT_NE(std::string::npos, res.find("parameter"));
}

TEST_F(Compile1, FuncDeclReturnVartype) {

    // Should compile.

    char const *inpl = "\
    managed struct DynamicSprite                                    \n\
    {                                                               \n\
    };                                                              \n\
                                                                    \n\
    struct RotatedView                                              \n\
    {                                                               \n\
        import static DynamicSprite *[]                             \n\
            CreateLoop(int view, int loop, int base_loop = 7);      \n\
    };                                                              \n\
                                                                    \n\
    static DynamicSprite *[]                                        \n\
        RotatedView::CreateLoop(int view, int loop, int base_loop)  \n\
    {                                                               \n\
        return null;                                                \n\
    }                                                               \n\
   ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, FuncHeader1) {

    // Can't have a specific array size in func parameters

    char const *inpl = "\
        void main(int a[15])                   \n\
        {                                      \n\
             return;                           \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("'15'"));
}

TEST_F(Compile1, FuncHeader2) {

    // Default for float parameter, an int value. Should fail

    char const *inpl = "\
        void Foo(float Param = 7);              \n\
        {                                      \n\
             return;                           \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("loat expression"));
}

TEST_F(Compile1, FuncHeader3) {

    // Integer default for managed parameter. Should fail
    char const *inpl = "\
        managed struct Payload                  \n\
        {                                       \n\
            float foo;                          \n\
        };                                      \n\
                                                \n\
        void Foo(Payload Param = 7);            \n\
        {                                       \n\
             return;                            \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("rameter default"));
}

TEST_F(Compile1, FuncExtenderHeaderFault1a) {

    char const *inpl = "\
        struct Weapon {                        \n\
            int Damage;                        \n\
        };                                     \n\
                                               \n\
        void Foo(this Holzschuh)               \n\
        {                                      \n\
            return;                            \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("Holzschuh"));
}

TEST_F(Compile1, FuncExtenderHeaderFault1b) {

    // A comma or paren should follow 'Weapon'

    char const *inpl = "\
        struct Weapon {                        \n\
            int Damage;                        \n\
        };                                     \n\
                                               \n\
        void Foo(static Weapon Of Mass Destruction) \n\
        {                                      \n\
            return;                            \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("'Of'"));
}

TEST_F(Compile1, FuncExtenderHeaderFault1c) {

    char const *inpl = "\
        struct Weapon {                        \n\
            int Damage;                        \n\
        };                                     \n\
                                               \n\
        void Foo(static Weapon *)              \n\
        {                                      \n\
            return;                            \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("tatic extender function"));
}

TEST_F(Compile1, FuncExtenderHeaderFault2) {

    char const *inpl = "\
        struct Weapon {                        \n\
            int Damage;                        \n\
        };                                     \n\
                                               \n\
        void Foo(this int)                     \n\
        {                                      \n\
            return;                            \n\
        }                                      \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("struct"));
}

TEST_F(Compile1, FuncDoubleExtender) {

    // Must not define a function with body twice.

    char const *inpl = "\
        struct Weapon {                         \n\
            int Damage;                         \n\
        };                                      \n\
                                                \n\
        int Foo(this Weapon *)                  \n\
        {                                       \n\
            return 1;                           \n\
        }                                       \n\
                                                \n\
        int Weapon::Foo(void)                   \n\
        {                                       \n\
            return 2;                           \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("defined"));
}

TEST_F(Compile1, FuncDoubleNonExtender) {

    char const *inpl = "\
        int Foo(int Bar)                       \n\
        {                                      \n\
            return 1;                          \n\
        }                                      \n\
        int Foo(int Bat)                       \n\
        {                                      \n\
            return 2;                          \n\
        }                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    std::string err = err_msg;
    EXPECT_NE(std::string::npos, err.find("defined"));
}

TEST_F(Compile1, FuncUndeclaredStruct1) {

    // Should fail, Struct doesn't have Func

    char const *inpl = "\
        managed struct Struct                       \n\
        {                                           \n\
            int Component;                          \n\
        };                                          \n\
                                                    \n\
        void Struct::Func(int Param)                \n\
        {                                           \n\
        }                                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Func"));
}

TEST_F(Compile1, FuncUndeclaredStruct2) {

    // Should succeed, Struct has Func

    char const *inpl = "\
        void Struct::Func(int Param)                \n\
        {                                           \n\
        }                                           \n\
                                                    \n\
        managed struct Struct                       \n\
        {                                           \n\
            void Func(int);                         \n\
        };                                          \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, FuncCall_MultidimensionalArray) {

    // Function parameter should be recognized as 1 parameter
    // even though it is an element of a 3-dimensional array.

    char const *inpl = "\
        int arr[10, 10, 10];        \n\
        import void Test(int x);    \n\
                                    \n\
        int game_start()            \n\
        {                           \n\
            Test(arr[1, 2, 3]);     \n\
        }                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, TypeEqComponent) {

    // A struct component may have the same name as a type.

    char const *inpl = "\
        builtin managed struct Room             \n\
        {                                       \n\
        };                                      \n\
                                                \n\
        builtin managed struct Character        \n\
        {                                       \n\
            readonly import attribute int Room; \n\
        };                                      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ExtenderFuncClash) {

    // Don't remember the struct of extender functions past their definition (and body, if applicable)

    char const *inpl = "\
        builtin struct Maths 							\n\
        { 												\n\
        }; 												\n\
        import int Abs(static Maths, int value);		\n\
        import int Max(static Maths, int a, int b);		\n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, MissingSemicolonAfterStruct1) {

    // Missing ";" after struct declaration; isn't a var decl either

    char const *inpl = "\
        enum bool { false = 0, true = 1 };      \n\
        struct CameraEx                         \n\
        {                                       \n\
            import static readonly attribute bool StaticTarget;  \n\
        }                                       \n\
                                                \n\
        bool get_StaticTarget(static CameraEx)  \n\
        {                                       \n\
            return 0;                           \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("orget a"));
}

TEST_F(Compile1, NewBuiltin1) {

    // Cannot do "new X;" when X is a builtin type

    char const *inpl = "\
        builtin managed struct DynamicSprite            \n\
        {                                               \n\
        };                                              \n\
                                                        \n\
        struct SpriteFont                               \n\
        {                                               \n\
            DynamicSprite *Glyph;                       \n\
            import void    CreateFromSprite();          \n\
        };                                              \n\
                                                        \n\
        void SpriteFont::CreateFromSprite()             \n\
        {                                               \n\
            this.Glyph = new DynamicSprite;             \n\
        }                                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("built-in"));
}

TEST_F(Compile1, NewArrayBuiltin1) {

    // Can do "new X[77];" when X is a builtin type because this will only
    // allocate a dynarray of pointers, not of X chunks

    char const *inpl = "\
        builtin managed struct DynamicSprite            \n\
        {                                               \n\
        };                                              \n\
                                                        \n\
        struct SpriteFont                               \n\
        {                                               \n\
            DynamicSprite *Glyphs[];                    \n\
            import void    CreateFromSprite();          \n\
        };                                              \n\
                                                        \n\
        void SpriteFont::CreateFromSprite()             \n\
        {                                               \n\
            this.Glyphs = new DynamicSprite[77];        \n\
        }                                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, MissingFunc) {

    // Must either import or define a function with body if you want to call it.
    // Also, check that the section is set correctly.

    char const *inpl = "\
\"__NEWSCRIPTSTART_HauntedHouse\"                       \n\
        int main()                                      \n\
        {                                               \n\
            return GhostFunc();                         \n\
        }                                               \n\
                                                        \n\
        int GhostFunc(float f = 0.0);                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_STREQ("HauntedHouse", mh.GetError().Section.c_str());
}

TEST_F(Compile1, FixupMismatch) {

    // Code cells that have an "import" fixup must point to the corresponding imports.
    // (This used to fail in combination with linenumbers turned on)

    char const *inpl = "\
        builtin managed struct InventoryItem    \n\
        {                                       \n\
            readonly int reserved[2];           \n\
        };                                      \n\
        import InventoryItem i400Mirror;        \n\
        import InventoryItem i400Key;           \n\
        import InventoryItem inventory[3];      \n\
                                                \n\
        int main()                              \n\
        {                                       \n\
            switch (inventory[1])               \n\
            {                                   \n\
            case i400Mirror:                    \n\
                break;                          \n\
            case i400Key:                       \n\
                break;                          \n\
            }                                   \n\
        }                                       \n\
        ";

    // Note: Don't use 'ccSetOption()' in Googletests.

    int compile_result = cc_compile(inpl, SCOPT_LINENUMBERS, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");

    // Sanity check for import fixups: The corresponding Bytecode must
    // point into the imports[] array, and the corresponding slot must
    // contain a non-empty string.
    for (size_t fixup_idx = 0; fixup_idx < scrip.fixups.size(); fixup_idx++)
    {
        if (FIXUP_IMPORT != scrip.fixuptypes[fixup_idx])
            continue;
        int const code_idx = scrip.fixups[fixup_idx];
        EXPECT_TRUE(code_idx > 0 && static_cast<size_t>(code_idx) < scrip.code.size());

        int const cv = scrip.code[code_idx];
        EXPECT_TRUE(cv >= 0);
        EXPECT_TRUE(static_cast<size_t>(cv) < scrip.imports.size());
        EXPECT_FALSE('\0' == scrip.imports[cv][0]);
    }
}

TEST_F(Compile1, ComponentOfNonStruct1) {

    // If a '.' follows something other than a struct then complain about that fact.
    // Do not complain about expecting and not finding a component.

    char const *inpl = "\
        struct MyStruct             \n\
        {                           \n\
            int i;                  \n\
        };                          \n\
                                    \n\
        void TestArray()            \n\
        {                           \n\
            MyStruct arr[100];      \n\
            arr.i = 0;              \n\
        }                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'.'"));
}

TEST_F(Compile1, ComponentOfNonStruct2) {

    // If a '.' follows something other than a struct then complain about that fact.
    // Do not complain about expecting and not finding a component.

    char const *inpl = "\
        void Test()     \n\
        {               \n\
            int i;      \n\
            i.j = 0;    \n\
        }               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'.'"));
}

TEST_F(Compile1, EmptySection) {

    // An empty last section should not result in an endless loop.

    char const *inpl = "\
\"__NEWSCRIPTSTART_FOO\"     \n\
\"__NEWSCRIPTSTART_BAR\"      \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, AutoptrDisplay) {

    // Autopointered types should not be shown with trailing ' ' in messages
    char const *inpl = "\
        internalstring autoptr builtin      \n\
            managed struct String           \n\
        {                                   \n\
        };                                  \n\
        void main() {                       \n\
            String s = 17;                  \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    ASSERT_EQ(std::string::npos, err_msg.find("'String '"));
}

TEST_F(Compile1, ReadonlyObjectWritableAttribute)
{
    // player is readonly, but player.InventoryQuantity[...] can be written to.

    char const *inpl = "\
        builtin managed struct Character                \n\
        {                                               \n\
            import attribute int InventoryQuantity[];   \n\
        };                                              \n\
                                                        \n\
        import readonly Character *player;              \n\
                                                        \n\
        void main()                                     \n\
        {                                               \n\
            player.InventoryQuantity[15] = 0;           \n\
        }                                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ImportAutoptr1) {

    // Import decls of funcs with autopointered returns must be processed correctly.

    char const *inpl = "\
        internalstring autoptr builtin      \n\
            managed struct String           \n\
        {                                   \n\
        };                                  \n\
                                            \n\
        import String foo(int);             \n\
                                            \n\
        String foo(int bar)                 \n\
        {                                   \n\
            return null;                    \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ImportAutoptr2) {

    // Import decls of autopointered variables must be processed correctly.

    char const *inpl = "\
        internalstring autoptr builtin      \n\
            managed struct String           \n\
        {                                   \n\
        };                                  \n\
                                            \n\
        import String foo;                  \n\
        String foo;                         \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, DynptrDynarrayMismatch1)
{
    // It is an error to assign a Dynpointer to a Dynarray variable

    char const *inpl = "\
        managed struct Strct                \n\
        {                                   \n\
            int Payload;                    \n\
        };                                  \n\
                                            \n\
        int foo ()                          \n\
        {                                   \n\
            Strct *o[] = new Strct;         \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("assign"));
}

TEST_F(Compile1, DynptrDynarrayMismatch1a)
{
    // It is an error to assign a Dynpointer to a Dynarray variable

    char const *inpl = "\
        managed struct Strct                \n\
        {                                   \n\
            int Payload;                    \n\
        };                                  \n\
                                            \n\
        int foo ()                          \n\
        {                                   \n\
            Strct *o[];                     \n\
            o= new Strct;                   \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("assign"));
}

TEST_F(Compile1, DynptrDynarrayMismatch2)
{
    // It is an error to assign a Dynarray to a Dynpointer variable

    char const *inpl = "\
        builtin managed struct Object       \n\
        {                                   \n\
            int Payload;                    \n\
        };                                  \n\
                                            \n\
        int foo ()                          \n\
        {                                   \n\
            Object *o = new Object[10];     \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("assign"));
}

TEST_F(Compile1, ZeroMemoryAllocation1)
{

    // If a struct type doesn't contain any variables then there are zero bytes 
    // to allocate. However, it _is_ legal to allocate a dynarray for the
    // struct. (Its elements could be initialized via other means than new.)

    char const *inpl = "\
        managed struct Strct                \n\
        {                                   \n\
        };                                  \n\
                                            \n\
        int foo ()                          \n\
        {                                   \n\
            Strct *o[] = new Strct[10];     \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ZeroMemoryAllocation2)
{
    // If a struct type doesn't contain any variables then there are zero
    // bytes to allocate. The Engine really doesn't like allocating 0 bytes

    char const *inpl = "\
        managed struct Strct                \n\
        {                                   \n\
        };                                  \n\
                                            \n\
        int foo ()                          \n\
        {                                   \n\
            Strct *o = new Strct;           \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Strct'"));
}

TEST_F(Compile1, ForwardStructManaged)
{
    // Forward-declared structs must be 'managed', so the
    // actual declaration must have the 'managed' keyword

    char const *inpl = "\
        managed struct Object;              \n\
        struct Object                       \n\
        {                                   \n\
            import attribute int Graphic;   \n\
        } obj;                              \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'managed'"));
}

TEST_F(Compile1, ForwardStructBuiltin1)
{
    // Either the forward decl and the actual decl must both be 'builtin'
    // or both be non-'builtin'.

    char const *inpl = "\
        managed struct Object;              \n\
        managed builtin struct Object       \n\
        {                                   \n\
        };                                  \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'builtin'"));
}

TEST_F(Compile1, ForwardStructBuiltin)
{
    // Either the forward decl and the actual decl must both be 'builtin'
    // or both be non-'builtin'.

    char const *inpl = "\
        builtin managed struct Object;      \n\
        managed struct Object               \n\
        {                                   \n\
        };                                  \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'builtin'"));
}

TEST_F(Compile1, ForwardStructAutoptr1)
{
    // Either the forward decl and the actual decl must both be 'autoptr'
    // or both be non-'autoptr'.

    char const *inpl = "\
        managed struct Object;              \n\
        managed builtin struct Object       \n\
        {                                   \n\
        };                                  \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'builtin'"));
}

TEST_F(Compile1, ForwardStructAutoptr2)
{
    // Either the forward decl and the actual decl must both be 'autoptr'
    // or both be non-'autoptr'.

    char const *inpl = "\
        builtin managed struct Object;      \n\
        managed struct Object               \n\
        {                                   \n\
        };                                  \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'builtin'"));
}

TEST_F(Compile1, FuncThenAssign)
{
    // A function symbol in front of an assignment
    // The compiler should complain about a missing '('  

    char const *inpl = "\
        import int GetTextHeight                    \n\
            (const string text, int, int width);    \n\
                                                    \n\
        builtin managed struct Character            \n\
        {                                           \n\
            readonly import attribute int Baseline; \n\
        };                                          \n\
                                                    \n\
        import readonly Character *player;          \n\
                                                    \n\
        int game_start()                            \n\
        {                                           \n\
            GetTextHeight                           \n\
            player.Baseline = 1;                    \n\
        }                                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'player'"));
}

TEST_F(Compile1, BuiltinForbidden)
{
    // Function names must not start with '__Builtin_'.

    char const *inpl = "\
        void __Builtin_TestFunc()   \n\
        {                           \n\
            return;                 \n\
        }                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("__Builtin_"));
}

TEST_F(Compile1, ReadonlyParameters1) {

    // Parameters may be declared "readonly" so that they cannot be
    // assigned to within the function.

    char const *inpl = "\
        int foo(readonly int bar)           \n\
        {                                   \n\
            bar++;                          \n\
            return bar;                     \n\
        }                                   \n\
                                            \n\
        int main ()                         \n\
        {                                   \n\
            return foo(5);                  \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_EQ(std::string::npos, err_msg.find("parameter list"));
    EXPECT_NE(std::string::npos, err_msg.find("readonly"));
}

TEST_F(Compile1, ReadonlyParameters2) {

    // "readonly" parameters can be assigned to other variables,
    // but they may not be modified themselves.
    // Contrast this to "const" parameters, they
    // may only assigned to variables that are "const" and 
    // may not be returned unless the return vartype is "const".
    // "Readonly" does NOT imply "const".
    // All the assignments in the function should be allowed.

    char const *inpl = "\
        int ReadonlyTest2(readonly int ReadOnly)    \n\
        {                                   \n\
            readonly int A = ReadOnly;      \n\
            int B;                          \n\
            B = ReadOnly;                   \n\
            int C = ReadOnly;               \n\
            return ReadOnly;                \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, EnumConstantExpressions)
{
    // Enum values to be evaluated at compile time

    char const *inpl = "\
        enum Bytes              \n\
        {                       \n\
            zero = 1 << 0,      \n\
            one = 1 << 1,       \n\
            two = 1 << 2,       \n\
        };                      \n\
                                \n\
        int main() {            \n\
            int i = two / 0;    \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'4 /"));
}

TEST_F(Compile1, IncrementReadonly)
{
    // No incrementing readonly vars

    char const *inpl = "\
        readonly int I;         \n\
                                \n\
        int main() {            \n\
            return ++I;         \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
  
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("eadonly"));
}

TEST_F(Compile1, SpuriousExpression)
{
    // Warn that '77' doesn't have any effect

    char const *inpl = "\
        int main() {            \n\
            77;                 \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;

    EXPECT_EQ(1u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, StaticThisExtender)
{
    // A 'static' extender function cannot have a 'this'.
    // This declaration should be written
    //     "import int foo (static Struct);"

    char const *inpl = "\
        managed struct Struct                   \n\
        {                                       \n\
            int Payload;                        \n\
        };                                      \n\
        import static int Foo(this Struct *);   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'static'"));
}

TEST_F(Compile1, ReachabilityAndSwitch1)
{
    // Mustn't complain about unreachable code at the end of a switch case

    char const *inpl = "\
        int main()          \n\
        {                   \n\
            int i;          \n\
            switch (i)      \n\
            {               \n\
            case 7:         \n\
                return -5;  \n\
            case 77:        \n\
                return -55; \n\
            default:        \n\
                return 555; \n\
            }               \n\
        }                   \n\
        ";

    int const compile_result = cc_compile(inpl, 0, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, IfClauseFloat)
{
    // Should complain that the if clause isn't vartype 'int'

    char const *inpl = "\
        managed struct Strct                \n\
        {                                   \n\
        };                                  \n\
                                            \n\
        float foo()                         \n\
        {                                   \n\
            if (foo())                      \n\
                return 1.0;                 \n\
            return 0.1;                     \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'float'"));
}

TEST_F(Compile1, SideEffectExpression1)
{
    // If a bracketed subexpression has a side effect then
    // the expression has a side effect.
    // Compiler shouldn't warn about an expression without side effects

    char const *inpl = "\
        builtin managed struct Character {              \n\
            int Payload;                                \n\
        };                                              \n\
        import readonly Character character[];          \n\
                                                        \n\
        int game_start()                                \n\
        {                                               \n\
            int i = 0;                                  \n\
            character[i++].Payload;                     \n\
        }                                               \n\
        ";

    int const compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, SideEffectExpression2)
{
    // A function symbol isn't suitable for an expression
    // that should have side effects.
    // Compiler should complain about 'SaveTheWorld;'

    char const *inpl = "\
        import int SaveTheWorld();      \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            SaveTheWorld;               \n\
        }                               \n\
        ";

    int const compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'('"));
}

TEST_F(Compile1, SideEffectExpression3)
{
    // A function symbol isn't suitable for an expression
    // that should have side effects.
    // Compiler should complain about 'Initialize;' in the 'for' loop

    char const *inpl = "\
        import int Initialize();        \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            for (Initialize; true; )    \n\
            { }                         \n\
        }                               \n\
        ";

    int const compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'('"));
}

TEST_F(Compile1, SideEffectExpression4)
{
    // A function symbol isn't suitable for an expression
    // that should have side effects.
    // Compiler should complain about 'Increment' in the 'for' loop

    char const *inpl = "\
        import int Increment();         \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            for (; ; Increment)         \n\
            { }                         \n\
        }                               \n\
        ";

 
    int const compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, DisallowStaticVariables)
{
    // AGS does not have static variables.

    char const *inpl = "\
        struct Struct       \n\
        {                   \n\
            static int Var; \n\
        };                  \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("tatic "));

}

TEST_F(Compile1, LongMin01) {

    // LONG_MAX + 1 is too large (when there isn't a '-' in front)

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int i = 2147483648;                 \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("ut of bounds"));
}

TEST_F(Compile1, LongMin02) {

    // LONG_MAX + 1 is too large (when there isn't a UNARY '-' in front)

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            int i = (5 - 2147483648);           \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("ut of bounds"));
}

TEST_F(Compile1, LongMin03) {

    // Can subtract LONG_MIN from LONG_MIN (result is 0)

    char const *inpl = "\
        int main()                                  \n\
        {                                           \n\
            int i = (- 2147483648 - -2147483648);   \n\
        }                                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, AssignmentInParameterList1)
{
    // An expression cannot contain an assignment symbol '='.
    // Each parameter must comprise an expression, no trailing symbols

    char const *inpl = "\
        int test(int x)     \n\
        {                   \n\
            int i = 0;      \n\
            test(i = 99);   \n\
        }                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'='"));
}

TEST_F(Compile1, CallUndefinedFunc) {

    // Function is called, but not defined with body or external
    // This should be flagged naming the function

    char const *inpl = "\
        struct Test             \n\
        {                       \n\
            static int F();     \n\
        };                      \n\
                                \n\
        int game_start()        \n\
        {                       \n\
            Test.F();           \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Test::F'"));
    EXPECT_NE(std::string::npos, err_msg.find("never defined"));
}

TEST_F(Compile1, CrementAsBinary1) {

    // Increment operator can't be used as a binary operator.

    char const *inpl = "\
        int game_start() {      \n\
            int a = 10;         \n\
            int b = 5;          \n\
            int c = a ++ b;     \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'++'"));
    EXPECT_NE(std::string::npos, err_msg.find("binary"));
}

TEST_F(Compile1, ReportMissingFunction) {

    // Function is called, but not defined with body or external
    // This should be flagged naming the function

    char const *inpl = "\
        void TpNZaFLjz3ajd();   \n\
                                \n\
        int game_start()        \n\
        {                       \n\
            TpNZaFLjz3ajd();    \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("pNZaFLjz3ajd"));
}

TEST_F(Compile1, ConstructorDeclaration1) {

    // Constructors are member functions which have name
    // identical to the name of a struct, and a type 'void'

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            import void Struct();      \n\
            int Payload;                \n\
        };                              \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorDeclaration2) {

    // Constructors in regular structs are not supported

    char const *inpl = "\
        struct Struct                   \n\
        {                               \n\
            import float Struct();      \n\
            int Payload;                \n\
        };                              \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorDeclaration3) {

    // Constructors must have return type 'void'

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            import float Struct();      \n\
            int Payload;                \n\
        };                              \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorDeclaration4) {

    // Constructors must not be static

    char const *inpl = "\
        managed struct Struct            \n\
        {                                \n\
            import static void Struct(); \n\
            int Payload;                 \n\
        };                               \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorDeclaration5) {

    // Constructors must not be protected

    char const *inpl = "\
        managed struct Struct               \n\
        {                                   \n\
            import protected void Struct(); \n\
            int Payload;                    \n\
        };                                  \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorDeclaration6) {

    // Constructors may be declared for any type in an inheritance

    char const *inpl = "\
        managed struct Ancester         \n\
        {                               \n\
            import void Ancester();     \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        managed struct Struct           \n\
            extends Ancester            \n\
        {                               \n\
            import void Struct();       \n\
        };                              \n\
        ";


    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ConstructorCall01) {

    // It's (normally) not okay to call a constructor as a function.

    char const *inpl = R"%&/(
        managed struct volvo
        {
            int payload;
            import void volvo();
        };

        void game_start()
        {
            volvo v = new volvo();
            v.volvo();
        }
                        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("onstructor"));
}

TEST_F(Compile1, ConstructorCall02) {

    // It's (normally) not okay to call a constructor as a function.

    char const *inpl = R"%&/(
        managed struct car
        {
            int payload;
            void car();
        };

        managed struct volvo extends car
        {
        };

        void game_start()
        {
            volvo v = new volvo();
            v.car();
        }
                        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("onstructor"));
}

TEST_F(Compile1, ConstructorCall03) {

    // No recursive calling the constructor.

    char const *inpl = R"%&/(
        managed struct volvo
        {
            int payload;
            import void volvo();
        };

        void volvo::volvo()
        {
            this.volvo();
        }
                        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("OK", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("onstructor"));
}

TEST_F(Compile1, ConstructorCall04) {

    // It's okay to call the constructor of an _ancester_ within a constructor
    // (so that the ancester elements can be initialized)

    char const *inpl = R"%&/(
        managed struct vehicle
        {
            writeprotected int max_speed;
            import void vehicle(int max_speed);
        };

        managed struct car extends vehicle
        {
        };

        managed struct volvo extends car
        {
            import void volvo();
        };

        void volvo::volvo()
        {
            this.vehicle(9);
        }
                        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ParensAfterNew01) {

    // Parentheses after 'new' are not required if there's no constructor

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct;     \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ParensAfterNew02) {

    // No trailing symbols allowed

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct 1.0; \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("1.0"));
}

TEST_F(Compile1, ParensAfterNew03) {

    // Parentheses after 'new' are okay
    // even when there isn't any constructor

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct();   \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ParensAfterNew04) {

    // No trailing symbols after the parentheses

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct()    \n\
                ();                     \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("("));
    EXPECT_EQ(9u, err_line);
}

TEST_F(Compile1, ParensAfterNew05) {

    // When there is an constructor, then it must be called

    char const *inpl = "\
        managed struct Struct           \n\
        {                               \n\
            import void Struct();       \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct;     \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    ASSERT_NE(std::string::npos, err_msg.find("parameter list"));
}

TEST_F(Compile1, ParensAfterNew06) {

    // Structs inherit constructors from their parents;
    // when there is *any* constructor, then it must be called

    char const *inpl = "\
        managed struct Ancester         \n\
        {                               \n\
            import void Ancester();     \n\
            int Payload;                \n\
        };                              \n\
                                        \n\
        managed struct Struct           \n\
            extends Ancester            \n\
        {                               \n\
        };                              \n\
                                        \n\
        int game_start()                \n\
        {                               \n\
            Struct *s = new Struct;     \n\
        }                               \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    ASSERT_NE(std::string::npos, err_msg.find("Ancester::Ancester"));
}

TEST_F(Compile1, ParensAfterNew07) {

    // When there is a constructor call,
    // then it must be called with the proper arguments

    char const *inpl = "\
        managed struct Struct               \n\
        {                                   \n\
            int Payload;                    \n\
            import void Struct(float);      \n\
        };                                  \n\
                                            \n\
        int game_start()                    \n\
        {                                   \n\
            Struct *s = new Struct();       \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#1"));
}

TEST_F(Compile1, ParensAfterNew08) {

    // No trailing symbols after the constructor call

    char const *inpl = "\
        managed struct Struct               \n\
        {                                   \n\
            int Payload;                    \n\
            import void Struct(float f);    \n\
        };                                  \n\
                                            \n\
        int game_start()                    \n\
        {                                   \n\
            Struct *s = new Struct(f:       \n\
                0.0)0;                      \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'0'"));
}

TEST_F(Compile1, DynarrayOfArray) {

    // Refuse a dynarray of an array

    char const *inpl = "\
        int game_start()                \n\
        {                               \n\
            float Test[][5, 7];         \n\
        }                               \n\
        ";

    // Note: Don't use 'ccSetOption()' in Googletests.
    // 'kNoOptions' is 0, so in particular, SCOPT_RTTIOPS is 0.

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, IdentUnknownMessage1)
{
    // When an unknown identifier comes up after an expression,
    // complain about that with a specific error message.

    char const *inpl = "\
        int foo ()                          \n\
        {                                   \n\
            int i;                          \n\
            while (i < Holzschuh)           \n\
            {}                              \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Holzschuh'"));
    EXPECT_NE(std::string::npos, err_msg.find("undeclared"));
}

TEST_F(Compile1, IdentUnknownMessage2)
{
    // When an unknown identifier comes up when an expression is expected,
    // complain about that with a specific error message.

    char const *inpl = "\
        int foo ()                          \n\
        {                                   \n\
            int i;                          \n\
            if (Holzschuh)                  \n\
            {}                              \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Holzschuh'"));
    EXPECT_NE(std::string::npos, err_msg.find("undeclared"));
}

TEST_F(Compile1, ExpressionNotFoundMessage2)
{
    // When others come up when an expression is expected,
    // complain about that

    char const *inpl = "\
        int foo ()                          \n\
        {                                   \n\
            int i;                          \n\
            if (do)                         \n\
            {}                              \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("an expression"));
    EXPECT_NE(std::string::npos, err_msg.find("'do'"));
}

TEST_F(Compile1, ImportWithBody) {

    // An "import" function must not be declared with body

    char const *inpl = "\
        import int func(void)               \n\
        {                                   \n\
            return 0;                       \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'import'"));
}

TEST_F(Compile1, ImpliedStaticFuncNonStaticCall01)
{
    // Within a static struct function, a non-static
    // attribute of the function cannot be called

    char const *inpl = R"%&/(
        managed struct Armor
        {
            int ArmorPayload;
            import attribute int Wizardy;
            import static Armor *ArmorFactory(int strength);
        };

        managed struct Helmet extends Armor
        { };

        int Test2(static Helmet)
        {
            return Wizardy++;
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Armor::Wizardy'"));
}

TEST_F(Compile1, ImpliedStaticFuncNonStaticCall02)
{
    // Within a static struct function, a non-static
    // attribute of the function cannot be called

    char const *inpl = R"%&/(
        managed struct Armor
        {
            int ArmorPayload;
            import readonly attribute int Wizardy[];
        };

        int game_start()
        {
            return Armor.Wizardy[5];
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'Armor::Wizardy'"));
}

TEST_F(Compile1, ReturnVoidExpressionFromVoidFunc) {

    // A 'void' function may return the result of a call to another 'void' function

    char const *inpl = "\
        void Func1()            \n\
        {                       \n\
        }                       \n\
        void Func2()            \n\
        {                       \n\
            return Func1();     \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile1, ReturnValueFromVoidFunc) {

    // A 'void' function may not return a non-void value

    char const *inpl = "\
        int Func1()             \n\
        {                       \n\
            return 1;           \n\
        }                       \n\
        void Func2()            \n\
        {                       \n\
            return Func1();     \n\
        }                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'void' function"));
}

TEST_F(Compile1, ImportVirtualFunction) {

    std::vector<AGS::Symbol> tokens;
    AGS::LineHandler lh;
    size_t cursor = 0;
    AGS::SrcList targ(tokens, lh, cursor);
    AGS::SymbolTable sym;

    char const *inpl = "\
        managed struct A                        \n\
        {                                       \n\
            import overridable void MyFunc();   \n\
        };                                      \n\
                                                \n\
        void A::MyFunc()                        \n\
        {                                       \n\
        }                                       \n\
        ";

    AGS::Scanner scanner = { inpl, false, targ, scrip, sym, mh };
    scanner.Scan();
    ASSERT_FALSE(mh.HasError());
    AGS::Parser parser = { targ, SCOPT_RTTIOPS, scrip, sym, mh };
    parser.Parse();
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");

    int structidx = sym.Find("A");
    int funcidx = sym.Find("A::MyFunc");
    ASSERT_TRUE(structidx != -1);
    ASSERT_TRUE(funcidx != -1);
    EXPECT_TRUE(sym.IsVirtualFunction(funcidx));
    EXPECT_EQ(1, sym.entries.at(structidx).VartypeD->VirtualTableCount);
    EXPECT_EQ(0, sym.entries.at(funcidx).FunctionD->VirtualIndex);
}

TEST_F(Compile1, ImportVirtualAttribute) {

    std::vector<AGS::Symbol> tokens;
    AGS::LineHandler lh;
    size_t cursor = 0;
    AGS::SrcList targ(tokens, lh, cursor);
    AGS::SymbolTable sym;

    char const *inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
                                                        \n\
        int A::get_MyAttr()                             \n\
        {                                               \n\
        }                                               \n\
                                                        \n\
        void A::set_MyAttr(int x)                       \n\
        {                                               \n\
        }                                               \n\
        ";

    AGS::Scanner scanner = { inpl, false, targ, scrip, sym, mh };
    scanner.Scan();
    ASSERT_FALSE(mh.HasError());
    AGS::Parser parser = { targ, SCOPT_RTTIOPS, scrip, sym, mh };
    parser.Parse();
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");

    int structidx = sym.Find("A");
    int attridx = sym.Find("A::MyAttr");
    int getteridx = sym.Find("A::get_MyAttr");
    int setteridx = sym.Find("A::set_MyAttr");
    ASSERT_TRUE(structidx != -1);
    ASSERT_TRUE(attridx != -1);
    ASSERT_TRUE(getteridx != -1);
    ASSERT_TRUE(setteridx != -1);
    EXPECT_TRUE(sym.IsVirtualAttribute(attridx));
    EXPECT_TRUE(sym.IsVirtualFunction(getteridx));
    EXPECT_TRUE(sym.IsVirtualFunction(setteridx));
    EXPECT_EQ(2, sym.entries.at(structidx).VartypeD->VirtualTableCount);
    EXPECT_EQ(0, sym.entries.at(getteridx).FunctionD->VirtualIndex);
    EXPECT_EQ(1, sym.entries.at(setteridx).FunctionD->VirtualIndex);
}

TEST_F(Compile1, OverrideVirtualFunction) {

    std::vector<AGS::Symbol> tokens;
    AGS::LineHandler lh;
    size_t cursor = 0;
    AGS::SrcList targ(tokens, lh, cursor);
    AGS::SymbolTable sym;

    char const *inpl = "\
        managed struct A                        \n\
        {                                       \n\
            import overridable void MyFunc();   \n\
        };                                      \n\
        managed struct B                        \n\
        {                                       \n\
            import overridable void MyFunc();   \n\
        };                                      \n\
        managed struct B2_1 extends B           \n\
        {                                       \n\
            import override void MyFunc();      \n\
            import overridable void MyFunc2();  \n\
        };                                      \n\
        managed struct B2_2 extends B           \n\
        {                                       \n\
            import overridable void MyFunc2();  \n\
            import override void MyFunc();      \n\
        };                                      \n\
        managed struct B3 extends B2_1          \n\
        {                                       \n\
            import override void MyFunc2();     \n\
            import overridable void MyFunc3();  \n\
            import overridable void MyFunc4();  \n\
        };                                      \n\
        ";

    AGS::Scanner scanner = { inpl, false, targ, scrip, sym, mh };
    scanner.Scan();
    ASSERT_FALSE(mh.HasError());
    AGS::Parser parser = { targ, SCOPT_RTTIOPS, scrip, sym, mh };
    parser.Parse();
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");

    // struct A
    {
        int structidx = sym.Find("A");
        int funcidx = sym.Find("A::MyFunc");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(funcidx != -1);
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx));
        EXPECT_EQ(1, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(funcidx).FunctionD->VirtualIndex);
    }

    // struct B
    {
        int structidx = sym.Find("B");
        int funcidx = sym.Find("B::MyFunc");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(funcidx != -1);
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx));
        EXPECT_EQ(1, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(funcidx).FunctionD->VirtualIndex);
    }

    // struct B2_1
    {
        int structidx = sym.Find("B2_1");
        ASSERT_TRUE(structidx != -1);
        int funcidx1 = sym.Find("B2_1::MyFunc");
        int funcidx2 = sym.Find("B2_1::MyFunc2");
        ASSERT_TRUE(funcidx1 != -1);
        ASSERT_TRUE(funcidx2 != -1);
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx1));
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx2));
        EXPECT_EQ(2, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(funcidx1).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(funcidx2).FunctionD->VirtualIndex);
    }

    // struct B2_2
    {
        int structidx = sym.Find("B2_2");
        ASSERT_TRUE(structidx != -1);
        int funcidx1 = sym.Find("B2_2::MyFunc");
        int funcidx2 = sym.Find("B2_2::MyFunc2");
        ASSERT_TRUE(funcidx1 != -1);
        ASSERT_TRUE(funcidx2 != -1);
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx1));
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx2));
        EXPECT_EQ(2, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(funcidx1).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(funcidx2).FunctionD->VirtualIndex);
    }

    // struct B3
    {
        int structidx = sym.Find("B3");
        ASSERT_TRUE(structidx != -1);
        int funcidx2 = sym.Find("B3::MyFunc2");
        int funcidx3 = sym.Find("B3::MyFunc3");
        int funcidx4 = sym.Find("B3::MyFunc4");
        ASSERT_TRUE(funcidx2 != -1);
        ASSERT_TRUE(funcidx3 != -1);
        ASSERT_TRUE(funcidx4 != -1);
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx2));
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx3));
        EXPECT_TRUE(sym.IsVirtualFunction(funcidx4));
        EXPECT_EQ(4, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(1, sym.entries.at(funcidx2).FunctionD->VirtualIndex);
        EXPECT_EQ(2, sym.entries.at(funcidx3).FunctionD->VirtualIndex);
        EXPECT_EQ(3, sym.entries.at(funcidx4).FunctionD->VirtualIndex);
    }
}

TEST_F(Compile1, OverrideVirtualAttribute) {

    std::vector<AGS::Symbol> tokens;
    AGS::LineHandler lh;
    size_t cursor = 0;
    AGS::SrcList targ(tokens, lh, cursor);
    AGS::SymbolTable sym;

    char const *inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
        managed struct B                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
        managed struct B2_1 extends B                   \n\
        {                                               \n\
            import override attribute int MyAttr;       \n\
            import overridable attribute int MyAttr2;   \n\
        };                                              \n\
        managed struct B2_2 extends B                   \n\
        {                                               \n\
            import overridable attribute int MyAttr2;   \n\
            import override attribute int MyAttr;       \n\
        };                                              \n\
        managed struct B3 extends B2_1                  \n\
        {                                               \n\
            import override attribute int MyAttr2;      \n\
            import overridable attribute int MyAttr3;   \n\
            import overridable attribute int MyAttr4;   \n\
        };                                              \n\
        ";

    AGS::Scanner scanner = { inpl, false, targ, scrip, sym, mh };
    scanner.Scan();
    ASSERT_FALSE(mh.HasError());
    AGS::Parser parser = { targ, SCOPT_RTTIOPS, scrip, sym, mh };
    parser.Parse();
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");

    // struct A
    {
        int structidx = sym.Find("A");
        int attridx = sym.Find("A::MyAttr");
        int getteridx = sym.Find("A::get_MyAttr");
        int setteridx = sym.Find("A::set_MyAttr");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(attridx != -1);
        ASSERT_TRUE(getteridx != -1);
        ASSERT_TRUE(setteridx != -1);
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx));
        EXPECT_EQ(2, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(getteridx).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(setteridx).FunctionD->VirtualIndex);
    }

    // struct B
    {
        int structidx = sym.Find("B");
        int attridx = sym.Find("B::MyAttr");
        int getteridx = sym.Find("B::get_MyAttr");
        int setteridx = sym.Find("B::set_MyAttr");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(attridx != -1);
        ASSERT_TRUE(getteridx != -1);
        ASSERT_TRUE(setteridx != -1);
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx));
        EXPECT_EQ(2, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(getteridx).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(setteridx).FunctionD->VirtualIndex);
    }

    // struct B2_1
    {
        int structidx = sym.Find("B2_1");
        int attridx1 = sym.Find("B2_1::MyAttr");
        int getteridx1 = sym.Find("B2_1::get_MyAttr");
        int setteridx1 = sym.Find("B2_1::set_MyAttr");
        int attridx2 = sym.Find("B2_1::MyAttr2");
        int getteridx2 = sym.Find("B2_1::get_MyAttr2");
        int setteridx2 = sym.Find("B2_1::set_MyAttr2");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(attridx1 != -1);
        ASSERT_TRUE(getteridx1 != -1);
        ASSERT_TRUE(setteridx1 != -1);
        ASSERT_TRUE(attridx2 != -1);
        ASSERT_TRUE(getteridx2 != -1);
        ASSERT_TRUE(setteridx2 != -1);
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx1));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx1));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx1));
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx2));
        EXPECT_EQ(4, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(getteridx1).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(setteridx1).FunctionD->VirtualIndex);
        EXPECT_EQ(2, sym.entries.at(getteridx2).FunctionD->VirtualIndex);
        EXPECT_EQ(3, sym.entries.at(setteridx2).FunctionD->VirtualIndex);
    }

    // struct B2_2
    {
        int structidx = sym.Find("B2_2");
        int attridx1 = sym.Find("B2_2::MyAttr");
        int getteridx1 = sym.Find("B2_2::get_MyAttr");
        int setteridx1 = sym.Find("B2_2::set_MyAttr");
        int attridx2 = sym.Find("B2_2::MyAttr2");
        int getteridx2 = sym.Find("B2_2::get_MyAttr2");
        int setteridx2 = sym.Find("B2_2::set_MyAttr2");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(attridx1 != -1);
        ASSERT_TRUE(getteridx1 != -1);
        ASSERT_TRUE(setteridx1 != -1);
        ASSERT_TRUE(attridx2 != -1);
        ASSERT_TRUE(getteridx2 != -1);
        ASSERT_TRUE(setteridx2 != -1);
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx1));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx1));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx1));
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx2));
        EXPECT_EQ(4, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(0, sym.entries.at(getteridx1).FunctionD->VirtualIndex);
        EXPECT_EQ(1, sym.entries.at(setteridx1).FunctionD->VirtualIndex);
        EXPECT_EQ(2, sym.entries.at(getteridx2).FunctionD->VirtualIndex);
        EXPECT_EQ(3, sym.entries.at(setteridx2).FunctionD->VirtualIndex);
    }

    // struct B3
    {
        int structidx = sym.Find("B3");
        int attridx2 = sym.Find("B3::MyAttr2");
        int getteridx2 = sym.Find("B3::get_MyAttr2");
        int setteridx2 = sym.Find("B3::set_MyAttr2");
        int attridx3 = sym.Find("B3::MyAttr3");
        int getteridx3 = sym.Find("B3::get_MyAttr3");
        int setteridx3 = sym.Find("B3::set_MyAttr3");
        int attridx4 = sym.Find("B3::MyAttr4");
        int getteridx4 = sym.Find("B3::get_MyAttr4");
        int setteridx4 = sym.Find("B3::set_MyAttr4");
        ASSERT_TRUE(structidx != -1);
        ASSERT_TRUE(attridx2 != -1);
        ASSERT_TRUE(getteridx2 != -1);
        ASSERT_TRUE(setteridx2 != -1);
        ASSERT_TRUE(attridx3 != -1);
        ASSERT_TRUE(getteridx3 != -1);
        ASSERT_TRUE(setteridx3 != -1);
        ASSERT_TRUE(attridx4 != -1);
        ASSERT_TRUE(getteridx4 != -1);
        ASSERT_TRUE(setteridx4 != -1);
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx2));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx2));
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx3));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx3));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx3));
        EXPECT_TRUE(sym.IsVirtualAttribute(attridx4));
        EXPECT_TRUE(sym.IsVirtualFunction(getteridx4));
        EXPECT_TRUE(sym.IsVirtualFunction(setteridx4));
        EXPECT_EQ(8, sym.entries.at(structidx).VartypeD->VirtualTableCount);
        EXPECT_EQ(2, sym.entries.at(getteridx2).FunctionD->VirtualIndex);
        EXPECT_EQ(3, sym.entries.at(setteridx2).FunctionD->VirtualIndex);
        EXPECT_EQ(4, sym.entries.at(getteridx3).FunctionD->VirtualIndex);
        EXPECT_EQ(5, sym.entries.at(setteridx3).FunctionD->VirtualIndex);
        EXPECT_EQ(6, sym.entries.at(getteridx4).FunctionD->VirtualIndex);
        EXPECT_EQ(7, sym.entries.at(setteridx4).FunctionD->VirtualIndex);
    }
}

TEST_F(Compile1, VirtualFunctionInvalidDeclarations) {

    // 'overridable' cannot be applied to a global function
    char const *inpl = "\
        import overridable void Func(); \n\
        ";

    int compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("isn't a struct member and so cannot be 'overridable' or 'override'"));
    mh.Clear();

    // 'override' cannot be applied to a global function
    inpl = "\
        import override void Func(); \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("isn't a struct member and so cannot be 'overridable' or 'override'"));
    mh.Clear();

    // Only managed struct can have 'overridable' functions
    inpl = "\
        struct A                                \n\
        {                                       \n\
            import overridable void MyFunc();   \n\
        };                                      \n\
        ";

    // Only managed struct can have 'overridable' functions
    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Only managed structs can have 'overridable' and 'override' functions"));
    mh.Clear();

    // Only managed struct can have 'override' functions
    inpl = "\
        struct A                                \n\
        {                                       \n\
            import override void MyFunc();      \n\
        };                                      \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Only managed structs can have 'overridable' and 'override' functions"));
    mh.Clear();

    // 'overridable' functions cannot be 'static'
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import static overridable void MyFunc();    \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Static functions cannot be 'overridable' or 'override'"));
    mh.Clear();

    // 'override' functions cannot be 'static'
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import static override void MyFunc();       \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Static functions cannot be 'overridable' or 'override'"));
    mh.Clear();

    // structs cannot be declared as 'overridable'
    inpl = "\
        overridable struct A                       \n\
        {                                          \n\
            int Variable;                          \n\
        };                                         \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Can only use 'overridable' in a struct member declaration"));
    mh.Clear();

    // variables cannot be declared as 'overridable'
    inpl = "\
        overridable int Variable;  \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Can only use 'overridable' in a struct member declaration"));
    mh.Clear();

    // variables cannot be declared as 'overridable' (even if they are in struct)
    inpl = "\
        managed struct A                           \n\
        {                                          \n\
            overridable int Variable;              \n\
        };                                         \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("A variable cannot be declared as 'overridable' or 'override'"));
    mh.Clear();

    // variables cannot be declared as 'override' (even if they are in struct)
    // cannot really do this test, because is superceded by "no parent to override" error

    // extender functions cannot be declared as `overridable`
    inpl = "\
        managed struct A                           \n\
        {                                          \n\
        };                                         \n\
        import overridable void ExFunc(this A*);   \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Extender functions cannot be declared as 'overridable' or 'override'"));
    mh.Clear();

    // extender functions cannot be declared as `override`
    inpl = "\
        managed struct A                           \n\
        {                                          \n\
        };                                         \n\
        import override void ExFunc(this A*);      \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Extender functions cannot be declared as 'overridable' or 'override'"));
    mh.Clear();
}

TEST_F(Compile1, VirtualFunctionInvalidOverride) {
    // Cannot override if no parent struct
    char const *inpl = "\
        managed struct A                    \n\
        {                                   \n\
            import override int MyFunc();   \n\
        };                                  \n\
        ";

    int compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("has no parent struct which member to override to"));
    mh.Clear();

    // Cannot replace same function with overridable
    inpl = "\
        managed struct A                        \n\
        {                                       \n\
            import overridable int MyFunc();    \n\
        };                                      \n\
                                                \n\
        managed struct B extends A              \n\
        {                                       \n\
            import overridable int MyFunc();    \n\
        };                                      \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'MyFunc' is defined as 'overridable' function in the parent struct"));
    mh.Clear();

    // Cannot override something that does not exist in parent
    inpl = "\
        managed struct A                        \n\
        {                                       \n\
            import overridable int MyFunc();    \n\
        };                                      \n\
                                                \n\
        managed struct B extends A              \n\
        {                                       \n\
            import override int AnotherFunc();  \n\
        };                                      \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("has no parent struct with a 'overridable' member 'AnotherFunc'"));
    mh.Clear();
}

TEST_F(Compile1, VirtualFunctionInvalidOverride2) {
    // Override's prototype must match
    const char *inpl = "\
        managed struct A                        \n\
        {                                       \n\
            import overridable int MyFunc();    \n\
        };                                      \n\
                                                \n\
        managed struct B extends A              \n\
        {                                       \n\
            import override int MyFunc(int x);  \n\
        };                                      \n\
        ";

    int compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'B::MyFunc' is declared with 1 explicit parameters here, 0 explicit parameters elsewhere"));
    mh.Clear();

    // Override's access qualifiers must match
    inpl = "\
        managed struct A                                    \n\
        {                                                   \n\
            import protected overridable int MyFunc();      \n\
        };                                                  \n\
                                                            \n\
        managed struct B extends A                          \n\
        {                                                   \n\
            import override int MyFunc();                   \n\
        };                                                  \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'B::MyFunc' has the qualifiers '' here but 'protected' elsewhere"));
    mh.Clear();
}

TEST_F(Compile1, VirtualAttributeInvalidOverride) {
    // Cannot override if no parent struct
    char const *inpl = "\
        managed struct A                            \n\
        {                                           \n\
            import override attribute int MyAttr;   \n\
        };                                          \n\
        ";

    int compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("has no parent struct which member to override to"));
    mh.Clear();

    // Cannot replace same attribute with overridable
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
                                                        \n\
        managed struct B extends A                      \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'MyAttr' is defined as 'overridable' attribute in the parent struct"));
    mh.Clear();

    // Cannot override something that does not exist in parent
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
                                                        \n\
        managed struct B extends A                      \n\
        {                                               \n\
            import override attribute int AnotherAttr;  \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("has no parent struct with a 'overridable' member 'AnotherAttr'"));
    mh.Clear();
}

TEST_F(Compile1, VirtualAttributeInvalidOverride2) {
    // Override's prototype must match
    char const *inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
                                                        \n\
        managed struct B extends A                      \n\
        {                                               \n\
            import override attribute float MyAttr;     \n\
        };                                              \n\
        ";

    int compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Type of 'B::MyAttr' is declared as 'float' here, as 'int' elsewhere"));
    mh.Clear();

    // Override's qualifiers must match
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable readonly attribute int MyAttr; \n\
        };                                              \n\
                                                        \n\
        managed struct B extends A                      \n\
        {                                               \n\
            import override attribute int MyAttr;       \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'B::MyAttr' has the qualifiers '' here but 'readonly' elsewhere"));
    mh.Clear();

    // Override's indexed property must match
    inpl = "\
        managed struct A                                \n\
        {                                               \n\
            import overridable attribute int MyAttr;    \n\
        };                                              \n\
                                                        \n\
        managed struct B extends A                      \n\
        {                                               \n\
            import override attribute int MyAttr[];     \n\
        };                                              \n\
        ";

    compile_result = cc_compile(inpl, SCOPT_RTTIOPS, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'B::MyAttr' is declared as indexed here but as regular elsewhere"));
    mh.Clear();
}
