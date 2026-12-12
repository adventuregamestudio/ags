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
#include <cstdio>
#include <stdarg.h>
#include "ac/common.h"
#include "ac/character.h"
#include "ac/display.h"
#include "ac/draw.h"
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/global_display.h"
#include "ac/global_screen.h"
#include "ac/global_translation.h"
#include "ac/overlay.h"
#include "ac/runtime_defines.h"
#include "ac/speech.h"
#include "ac/string.h"
#include "debug/debug_log.h"
#include "font/fonts.h"
#include "game/roomstruct.h"
#include "main/game_run.h"

using namespace AGS::Common;

extern RoomStruct thisroom;
extern GameSetupStruct game;

void DisplayAtYImpl(int ypos, const char *texx, const TopBarSettings *topbar, bool as_speech);

void Display(AGS_FORMAT_STRING_ARG const char *texx, ...)
{
    va_list ap;
    va_start(ap, texx);
    String text = String::FromFormatV(get_translation(texx), ap);
    va_end(ap);
    DisplayAtY(-1, text.GetCStr());
}

void DisplaySimple(const char *text)
{
    DisplayAtY(-1, text);
}

void DisplayMB(const char *text)
{
    DisplayAtYImpl(-1, text, nullptr, false);
}

void DisplayTopBar(int ypos, int ttexcol, int backcol, const char *title, const char *text)
{
    if (ypos > 0)
        play.top_bar_ypos = ypos;
    if (ttexcol > 0)
        play.top_bar_textcolor = ttexcol;
    if (backcol > 0)
        play.top_bar_backcolor = backcol;

    int font;
    // they want to customize the font
    if (play.top_bar_font >= 0)
        font = play.top_bar_font;
    else
        font = FONT_NORMAL;
    int height = get_font_height_outlined(font) + play.top_bar_borderwidth * 2 + 1;

    // get_translation sets source_text_length, which GetTextDisplayTime below reads
    // for the text: keep the text's.
    // FIXME: refactor source_text_length and get rid of this ugly hack!
    const int text_source_length = source_text_length;
    const TopBarSettings topbar(get_translation(title), font, height);
    source_text_length = text_source_length;

    // DisplaySpeech normally sets this up, but since we're not going via it...
    if (play.speech_skip_style & SKIP_AUTOTIMER)
        play.messagetime = GetTextDisplayTime(text);

    DisplayAtYImpl(play.top_bar_ypos, text, &topbar, game.options[OPT_ALWAYSSPCH] != 0);
}

void DisplayAt(int xxp, int yyp, int widd, const char *text)
{
    if (play.screen_is_faded_out)
        debug_script_warn("Blocking Display call during fade-out.");

    if (widd < 1)
        widd = play.GetUIViewport().GetWidth() / 2;
    if (xxp < 0)
        xxp = play.GetUIViewport().GetWidth() / 2 - widd / 2;
    display_at(xxp, yyp, widd, text, nullptr);
}

void DisplayAtYImpl(int ypos, const char *texx, const TopBarSettings *topbar, bool as_speech)
{
    const Rect &ui_view = play.GetUIViewport();
    if ((ypos < -1) || (ypos >= ui_view.GetHeight()))
        quitprintf("!DisplayAtY: invalid Y co-ordinate supplied (used: %d; valid: 0..%d)", ypos, ui_view.GetHeight());
    if (play.screen_is_faded_out)
        debug_script_warn("Blocking Display call during fade-out.");

    // Display("") ... a bit of a stupid thing to do, so ignore it
    if (texx[0] == 0)
        return;

    if (as_speech)
    {
        // Message displayed as speech, using current speech style
        DisplaySpeechAt(-1, ypos, -1, game.playercharacter, texx);
    }
    else
    {
        // Normal "Display" in text box
        display_at(-1, ypos, ui_view.GetWidth() / 2 + ui_view.GetWidth() / 4, get_translation(texx), topbar);
    }
}

void DisplayAtY(int ypos, const char *texx)
{
    DisplayAtYImpl(ypos, texx, nullptr, game.options[OPT_ALWAYSSPCH] != 0);
}

void DisplaySpeechAt(int xx, int yy, int wii, int aschar, const char *spch)
{
    display_speech(get_translation(spch), aschar, xx, yy, wii, true /*not auto-pos*/, false /* not thought */);
}

// [DEPRECATED] left only for use in Display, replace/merge with modern function
static int CreateTextOverlay(int xx, int yy, int wii, int fontid, int text_color, const char *text, int over_type,
    DisplayTextStyle style, int speech_for_char)
{
    // allow DisplaySpeechBackground to be shrunk
    DisplayTextShrink allow_shrink = (speech_for_char >= 0) ? kDisplayTextShrink_Left : kDisplayTextShrink_None;
    auto *over = Overlay_CreateTextCore(false, xx, yy, wii, fontid, text_color, text, over_type, style, allow_shrink,
        speech_for_char);
    return over ? over->GetID() : 0;
}

// [DEPRECATED] but still used by Character_SayBackground, might merge since there are no other instances
int DisplaySpeechBackground(int charid, const char *speel)
{
    // remove any previous background speech for this character
    // TODO: have a map character -> bg speech over?
    const auto &overs = get_overlays();
    for (size_t i = 0; i < overs.size(); ++i)
    {
        if (overs[i].GetCharacterRef() == charid)
        {
            remove_screen_overlay(i);
            break;
        }
    }

    int ovrl = CreateTextOverlay(0, 0, play.GetUIViewport().GetWidth() / 2, FONT_SPEECH, game.chars[charid].talkcolor,
        get_translation(speel), OVER_CUSTOM, kDisplayTextStyle_Overchar, charid);

    auto *over = get_overlay(ovrl);
    over->SetAsSpeech(charid, GetTextDisplayTime(speel, 1));
    return ovrl;
}
