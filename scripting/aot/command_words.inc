// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_COMMAND_WORDS_INCLUDED
    #endinput
#endif
#define _AOT_COMMAND_WORDS_INCLUDED

// AOT: which text AOT puts into a server command. A name read from the map
// or from a file (a stage, the map's own name) goes to the server only when
// it is one plain word: letters, digits, "_", "-" and ".", and the few more
// characters a caller names (a path's "/"). AOT also quotes it. Text only, no
// game state: the plugin and its unit test (tests/aot_command_words_test.sp)
// both include it.

// The text is one plain word that is safe in a server command.
stock bool IsAotCommandWord(const char[] text, const char[] alsoAllowed = "")
{
    if (text[0] == '\0')
    {
        return false;
    }
    for (int index = 0; text[index] != '\0'; index++)
    {
        int current = text[index];
        bool plain = (current >= 'a' && current <= 'z') || (current >= 'A' && current <= 'Z') || (current >= '0' && current <= '9') || current == '_' || current == '-' || current == '.';
        if (!plain && FindCharInString(alsoAllowed, text[index]) == -1)
        {
            return false;
        }
    }
    return true;
}
