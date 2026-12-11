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

#include "cc_parser_test_lib.h"


// The vars defined here are provided in each test that is in category "Compile1"
class Compile2 : public ::testing::Test
{
public:
    FlagSet const kNoOptions = 0u;

protected:
    ccCompiledScript scrip = ccCompiledScript(); // Note: calls Init();
    MessageHandler mh;

    Compile2()
    {
		// Initialisations for each test
        // Note: Don't use 'ccSetOption()', 'ccResetOptions()' etc.
        // googletests are often called in parallel, and these clobber each other
    }
};

TEST_F(Compile2, CompileTimeConstant1)
{
    char const *inpl = "\
        const int CI = 4711;                    \n\
        const float Euler = 2.718281828459045;  \n\
        const float AroundOne = Euler / Euler;  \n\
        float Array[CI];                        \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CompileTimeConstant2)
{
    char const *inpl = "\
        int main() {                            \n\
            while (1)                           \n\
            {                                   \n\
                const int CI2 = 4712;           \n\
            }                                   \n\
            float CI2;                          \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CompileTimeConstant3)
{
    char const *inpl = "\
        struct Str                          \n\
        {                                   \n\
            int stuff;                      \n\
            const int foo = 17;             \n\
            static const int foo_squared =  \n\
                Str.foo * Str.foo;          \n\
        } s;                                \n\
                                            \n\
        int main() {                        \n\
            return s.foo;                   \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CompileTimeConstant4a)
{
    char const *inpl = "\
        import const int C = 42; \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("import"));
}

TEST_F(Compile2, CompileTimeConstant4b)
{
    char const *inpl = "\
        readonly const int C = 42; \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("readonly"));
}

TEST_F(Compile2, CompileTimeConstant5a)
{
    // Cannot define a compile-time constant of type 'short'

    char const *inpl = "\
        const short S = 42; \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'short'"));  
}

TEST_F(Compile2, CompileTimeConstant5b)
{
    // Cannot define a compile-time constant array

    char const *inpl = "\
        const int C[]; \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("array"));
}

TEST_F(Compile2, CompileTimeConstant5c)
{
    // Misplaced '[]'

    char const *inpl = "\
        const int[] C; \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'['"));
}

TEST_F(Compile2, CompileTimeConstant6)
{
    // Can't re-use a compile-time constant that is in use

    char const *inpl = "\
            const float pi = 3.14;  \n\
        int main() {                \n\
            float pi = 3.141;       \n\
        }                           \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("in use"));
}

TEST_F(Compile2, BinaryCompileTimeEval1) {

    // Checks binary compile time evaluations for integers.

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (4 + 3) / 0;                 \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'7 /"));
}

TEST_F(Compile2, BinaryCompileTimeEval2) {

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (1073741824 + 1073741824);   \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Overflow"));

}

TEST_F(Compile2, BinaryCompileTimeEval3) {

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (1073741824 + 1073741823);   \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CTEvalIntPlus1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (4 + 3) / 0;                 \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'7 /"));
}

TEST_F(Compile2, CTEvalIntPlus2) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (1073741824 + 1073741824);   \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Overflow"));
}

TEST_F(Compile2, CTEvalIntPlus3) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (-1073741824 + -1073741823); \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}


TEST_F(Compile2, CTEvalIntMinus1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (83 - 95) / 0;               \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'-12 /"));
}

TEST_F(Compile2, CTEvalIntMinus2) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (-1073741824 - 1073741824);  \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Overflow"));

}

TEST_F(Compile2, CTEvalIntMinus3) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (-1073741824 - 1073741823);  \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CTEvalIntMultiply1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (33 * -39) / 0;              \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'-1287 /"));
}

TEST_F(Compile2, CTEvalIntMultiply2) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (46341 * 46341);             \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Overflow"));

}

TEST_F(Compile2, CTEvalIntMultiply3) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (46341 * 46340);             \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, CTEvalIntDivide) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (52 / 8) / 0;                \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'6 /"));
}

TEST_F(Compile2, CTEvalIntModulo1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (95 % 17) / 0;               \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'10 /"));

}

TEST_F(Compile2, FloatModulo1) {

    // No modulo-assign for floats

    char const *inpl = "\
        void game_start()                       \n\
        {                                       \n\
            float f = 17.0;                     \n\
            f %= 7.0;                           \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("%="));
    EXPECT_NE(std::string::npos, err_msg.find("float"));
}

TEST_F(Compile2, CTEvalIntModulo2) {


    char const *inpl = inpl = "\
        int main()                              \n\
        {                                       \n\
            return (46341 % -0);                \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Modulo zero"));
}

TEST_F(Compile2, CTEvalIntShiftLeft1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (60 << 3) / 0;               \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'480 /"));
}

TEST_F(Compile2, CTEvalIntShiftLeft2) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return 536870912 << 3;              \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("Overflow"));
}

TEST_F(Compile2, CTEvalIntShiftLeft3) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (-1073 << 4) / 0; \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'-17168 /"));
}

TEST_F(Compile2, CTEvalIntShiftLeft4) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (1073 << 0) / 0; \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'1073 /"));
}

TEST_F(Compile2, CTEvalIntShiftLeft5) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return 1073 << -5;                  \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("egative shift"));
}

TEST_F(Compile2, CTEvalIntShiftLeft6) {


    char const* inpl = "\
        int main()                              \n\
        {                                       \n\
            return (0xFF << 24) / 0;            \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const& err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("-16777216"));
}

TEST_F(Compile2, CTEvalIntShiftRight1) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (60 >> 3) / 0;               \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'7 /"));
 }

TEST_F(Compile2, CTEvalIntShiftRight2) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (-10730 >> 4) / 0; \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'-671 /"));

}

TEST_F(Compile2, CTEvalIntShiftRight3) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (1073 >> 0) / 0; \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'1073 /"));
}

TEST_F(Compile2, CTEvalIntShiftRight4) {


    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return 1073 >> -5;                  \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("egative shift"));
}

TEST_F(Compile2, CTEvalIntComparisons) {

    // Will fail as soon as any one of those comparisons go awry

    char const *inpl = "\
        int main()                          \n\
        {                                   \n\
            return                          \n\
                (          (7 == 77)        \n\
                + 2 *      (7 >= 77)        \n\
                + 4 *      (7 >  77)        \n\
                + 8 *      (7 <= 77)        \n\
                + 16 *     (7 <  77)        \n\
                + 32 *     (7 != 77)        \n\
                + 64 *     (77 == 7)        \n\
                + 128 *    (77 >= 7)        \n\
                + 256 *    (77 >  7)        \n\
                + 512 *    (77 <= 7)        \n\
                + 1024 *   (77 <  7)        \n\
                + 2048 *   (77 != 7)        \n\
                + 4096 *   (77 == 77)       \n\
                + 81928 *  (77 >= 77)       \n\
                + 16384 *  (77 >  77)       \n\
                + 32768 *  (77 <= 77)       \n\
                + 65536 *  (77 <  77)       \n\
                + 131072 * (77 != 77)) / 0; \n\
        }                                   \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'121280 /"));
}

TEST_F(Compile2, CTEvalBitOps) {

    char const *inpl = "\
        int main()                        \n\
        {                                 \n\
            return                        \n\
                (          (0 & 0)        \n\
                + 2 *      (0 | 0)        \n\
                + 4 *      (0 ^ 0)        \n\
                + 8 *      (0 & 3)        \n\
                + 16 *     (0 | 3)        \n\
                + 32 *     (0 ^ 3)        \n\
                + 64 *     (3 & 0)        \n\
                + 128 *    (3 | 0)        \n\
                + 256 *    (3 ^ 0)        \n\
                + 512 *    (3 & 3)        \n\
                + 1024 *   (3 | 3)        \n\
                + 2048 *   (3 ^ 3)) / 0;  \n\
        }                                 \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'5904 /"));
}

TEST_F(Compile2, CTEvalBitNeg) {

    char const *inpl = "\
        int main()                        \n\
        {                                 \n\
            return (~660753869) / 0;      \n\
        }                                 \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'-660753870 /"));
}

TEST_F(Compile2, CTEvalLogicalOps) {

    char const *inpl = "\
        int main()                              \n\
        {                                       \n\
            return (  100000000 *   (!!7) +     \n\
                      10000000 *    (! 7) +     \n\
                      1000000 *     (! 0) +     \n\
                      100000 *      (5 || 7) +  \n\
                      10000 *       (7 || 0) +  \n\
                      1000 *        (0 || 7) +  \n\
                      100 *         (5 && 7) +  \n\
                      10 *          (7 && 0) +  \n\
                                    (0 && 7) ) / 0;   \n\
        }                                       \n\
        ";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());
    
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'101577700 /"));
}

TEST_F(Compile2, ParamIsFunc) {

    char const *inpl = R"&/(
        int crash(int crash, int x)
        { }
    )&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;
    size_t err_line = mh.GetError().Lineno;
    EXPECT_EQ(0u, mh.WarningsCount());

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'crash'"));
}

TEST_F(Compile2, MultiDimCharArrayToString) {

    // A character array with more than 1 dimension cannot be
    // converted to 'const string'.

    char const *inpl = R"%&/(
        int test(const string s)
        {
            char arr[5][7];
            return test(arr);
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("convert"));
}

TEST_F(Compile2, ArrayInitLiteralOverflow) {

    // Can't initialize the array because the literal
    // including the terminal '\0' is too long

    char const *inpl = R"%&/(
        char arr[5] = "Super";
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("too long"));
}

TEST_F(Compile2, ArrayInitSequenceTooLong) {

    // Too many values to initialize an array of 5 elements

    char const *inpl = R"%&/(
        short arr[5] = { 1, 2, 3, 4, 5, 6 };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("at most 5"));
}

TEST_F(Compile2, ArrayInitNamedUnnamedMix01) {

    // Can't mix unnamed and named entries in
    // array initialization sequence

    char const *inpl = R"%&/(
        short arr[5] = { 1, 2: 5 };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("':'"));
}

TEST_F(Compile2, ArrayInitNamedUnnamedMix02) {

    // Can't mix unnamed and named entries in
    // array initialization sequence

    char const *inpl = R"%&/(
        short arr[5] = { 0: 1, 2, };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("':'"));
}

TEST_F(Compile2, ArrayInitNamedOutOfRange01) {

    // Element's "name" must be a valid array index

    char const *inpl = R"%&/(
        short arr[5] = { (3 - 5) / 2: 1 };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("too low"));
}

TEST_F(Compile2, ArrayInitNamedOutOfRange02) {

    // Element's "name" must be a valid array index

    char const *inpl = R"%&/(
        short arr[5] = { 5: 1 };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("too high"));
}

TEST_F(Compile2, ArrayInitNamedDouble) {

    // Can't initialize same element twice

    char const *inpl = R"%&/(
        short arr[5] = { 3: 1,
                         3: 2, };
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("3"));
}

TEST_F(Compile2, InitManaged01)
{
    
    char const *inpl = R"%&/(
        managed struct Foo
        {
            int Payload;
        } Var = new Foo;
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'null'"));
}

TEST_F(Compile2, InitManaged02)
{
    
    char const *inpl = R"%&/(
        int List[] = new int;
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'null'"));
}

TEST_F(Compile2, FormatFunction01)
{
    // Only one function parameter can be marked with '__format'.

    char const *inpl = R"%&/(
        import void foo(
            int dummy1,
            __format const string f,
            __format string ff, ...);
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#3"));
    EXPECT_NE(std::string::npos, err_msg.find("'__format'"));
}

TEST_F(Compile2, FormatFunction02)
{
    // '__format' parameter must be (const) 'string' or 'String'

    char const *inpl = R"%&/(
        import void foo(
            __format int flups,
            const string f,
            string dummy2, ...);
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#1"));
    EXPECT_NE(std::string::npos, err_msg.find("'__format'"));
    EXPECT_NE(std::string::npos, err_msg.find("'int'"));
}

TEST_F(Compile2, FormatFunction03)
{
    // Parameter #4 should be a string, but the
    // compiler will not check a variable as format string

    std::string inpl = kAgsHeaderBool;
    inpl += kAgsHeaderString;
    inpl += R"%&/(
        import void foo(
            int dummy1,
            __format const string f,
            string dummy, ...);

        int game_start()
        {
            String fmt = "Give me a %s";
            foo(15, fmt, fmt, 17, 49);
        }
        )%&/";

    int compile_result = cc_compile(inpl.c_str(), kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, FormatFunction04)
{
    // Parameter #4 should be an int

    char const *inpl = R"%&/(
        import void foo(
            int dummy1,
            __format const string f,
            string dummy, ...);

        int game_start()
        {
            foo(15, "Give me a %15d %% ", "dummy", "oops");
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("#4"));
    EXPECT_NE(std::string::npos, err_msg.find("'%15d'"));
}

TEST_F(Compile2, FormatFunction05)
{
    // Too many variadic arguments for the format string

    char const *inpl = R"%&/(
        import void foo(
            int dummy1,
            __format const string f,
            string dummy, ...);

        int game_start()
        {
            foo(15, "%% I'm %s %%", "Thick", "Rick", "oops");
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("variadic arg"));
}

TEST_F(Compile2, FormatFunction06)
{
    // Too few variadic arguments for the format string,
    // format string ends on '%'

    char const *inpl = R"%&/(
        import void foo(
            int dummy1,
            __format const string f,
            string dummy, ...);

        int game_start()
        {
            foo(15, "I'm %s %", "Thick");
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("variadic arg"));
}

TEST_F(Compile2, FormatFunction07)
{
    // Modifiers and new format specifiers

    char const *inpl = R"%&/(
        import void foo(__format const string f, ...);

        int game_start()
        {
            foo("%u %3i %X %.3e", 3, 99, 0xaf, 3.14);
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}


TEST_F(Compile2, FormatFunction08)
{
    // Modifiers and new format specifiers

    char const *inpl = R"%&/(
        import void foo(__format const string f, ...);
        managed struct str { int Payload; };

        int game_start()
        {
            str *s = new str;
            str s_array[] = new str[10];
            foo("%p %p", s_array, s);
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, NullAsConstOldstringArgument) {

    // Must be able to assign 'null' to a "const string" parameter

    char const *inpl = R"%&/(
        int func(const string s)
        {
            func(null);
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, NullAsStringArgument) {

    // Must be able to assign 'null' to a String parameter

    std::string inpl = R"%&/(
        int func(__format String s, ...)
        {
            func(null);
            func("%s", null);
        }
        )%&/";

    inpl = kAgsHeaderBool + (kAgsHeaderString + inpl);

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
}

TEST_F(Compile2, Unexpected_Undefined) {

    // Should complain about "undeclared" function instead of "unexpected" symbol
    // Undefined symbol should be reported for line #9, not earlier

    std::string inpl = R"%&/(
        void game_start()
        {
            int i;




            func(null);
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string const &err_msg = mh.GetError().Message;

    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("ndeclared"));
    ASSERT_EQ(9, mh.GetError().Lineno);
}

TEST_F(Compile2, BaseAccess) {

    // Cannot use 'base' in a non-struct's function
    char const *inpl = R"%&/(
        void Func()
        {
            base.BaseFunc();
        }
        )%&/";

    int compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    std::string err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'base' is only legal in a function of a struct, that extends a parent struct"));
    mh.Clear();

    // Cannot use 'base' if a struct does not have a parent
    inpl = R"%&/(
        struct A
        {
            import void Func();
        };

        void A::Func()
        {
            base.BaseFunc();
        }
        )%&/";

    compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'base' is only legal in a function of a struct, that extends a parent struct"));
    mh.Clear();

    // Cannot use 'base' in a static function
    inpl = R"%&/(
        struct A
        {
            import void FuncA();
        };

        struct B extends A
        {
            import static void FuncB();
        };

        static void B::FuncB()
        {
            base.FuncA();
        }
        )%&/";

    compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STRNE("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    EXPECT_NE(std::string::npos, err_msg.find("'base' is only legal in a non-static function"));
    mh.Clear();

    // Valid use of 'base'
    inpl = R"%&/(
        struct A
        {
            import void FuncA();
        };

        struct B extends A
        {
            import void FuncB();
        };

        void B::FuncB()
        {
            base.FuncA();
        }
        )%&/";

    compile_result = cc_compile(inpl, kNoOptions, scrip, mh);
    err_msg = mh.GetError().Message;
    ASSERT_STREQ("Ok", mh.HasError() ? err_msg.c_str() : "Ok");
    mh.Clear();
}
