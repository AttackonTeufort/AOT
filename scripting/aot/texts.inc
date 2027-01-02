// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
// What players read, each in their own language: chat, hints, the centre of
// the screen, HUD texts, menus and votes.
//
// The code holds the English text, and that text is also the phrase's name in
// translations/aot.phrases.txt and translations/<language>/aot.phrases.txt.
// So a server without those files, or a text not in them, shows English and
// nothing stops. Rules, checked by tools/phrases.test.ts:
//
//   - a phrase is a whole sentence with %d and %s only (a name goes in as
//     text, GetAotShownName), and has no line break and no colour code
//   - every language has every phrase, with the same values in it
//   - filled in, it fits its message in every language: 250 bytes of chat,
//     127 characters of hint, 512 bytes of menu page
//
// Not here: answers to admin commands, the server console and the logs. They
// stay English.

#define AOT_PHRASES "aot.phrases"

// A chat line takes 250 bytes, and "[AOT] " with its colours is 8 of them.
#define AOT_CHAT_TEXT 243
#define AOT_HINT_TEXT 254
#define AOT_MENU_TITLE 256
// Between two parts of a text on the screen: an empty line. TF2 leaves out a
// line with nothing on it, so it holds a space.
#define AOT_GAP "\n \n"
// A TF2 name has 31 bytes at most; another plugin can make it longer.
#define AOT_SHOWN_NAME 49

void InitAotTexts()
{
    char path[PLATFORM_MAX_PATH];
    BuildPath(Path_SM, path, sizeof(path), "translations/%s.txt", AOT_PHRASES);
    if (!FileExists(path))
    {
        LogMessage("AOT: %s is missing, so players read English only; copy the translations folder of the release", path);
        return;
    }
    LoadTranslations(AOT_PHRASES);
}

bool IsAotReader(int client)
{
    return client > 0 && client <= MaxClients && IsClientInGame(client) && !IsFakeClient(client);
}

// phrase as client reads it, with its values. In each function below that
// takes values, the number is the place VFormat reads from: the phrase itself
// for "%t", what follows it for the English text.
void AotText(int client, char[] text, int size, const char[] phrase, any ...)
{
    SetGlobalTransTarget(client);
    if (TranslationPhraseExists(phrase))
    {
        VFormat(text, size, "%t", 4);
        return;
    }
    VFormat(text, size, phrase, 5);
}

// A chat line for one player.
void AotChat(int client, const char[] phrase, any ...)
{
    if (!IsAotReader(client))
    {
        return;
    }
    char text[AOT_CHAT_TEXT];
    SetGlobalTransTarget(client);
    if (TranslationPhraseExists(phrase))
    {
        VFormat(text, sizeof(text), "%t", 2);
    }
    else
    {
        VFormat(text, sizeof(text), phrase, 3);
    }
    PrintToChat(client, "\x04[AOT]\x01 %s", text);
}

// A chat line for everybody.
void AotChatAll(const char[] phrase, any ...)
{
    char text[AOT_CHAT_TEXT];
    bool known = TranslationPhraseExists(phrase);
    for (int client = 1; client <= MaxClients; client++)
    {
        if (!IsAotReader(client))
        {
            continue;
        }
        SetGlobalTransTarget(client);
        if (known)
        {
            VFormat(text, sizeof(text), "%t", 1);
        }
        else
        {
            VFormat(text, sizeof(text), phrase, 2);
        }
        PrintToChat(client, "\x04[AOT]\x01 %s", text);
    }
}

// The answer to a player's command, where it was typed: chat or the console.
void AotReply(int client, const char[] phrase, any ...)
{
    char text[AOT_CHAT_TEXT];
    SetGlobalTransTarget(client);
    if (TranslationPhraseExists(phrase))
    {
        VFormat(text, sizeof(text), "%t", 2);
    }
    else
    {
        VFormat(text, sizeof(text), phrase, 3);
    }
    if (GetCmdReplySource() == SM_REPLY_TO_CHAT)
    {
        ReplyToCommand(client, "\x04[AOT]\x01 %s", text);
        return;
    }
    ReplyToCommand(client, "[AOT] %s", text);
}

// A player's name inside a phrase, cut so the line still fits.
void GetAotShownName(int client, char[] name, int size)
{
    if (!GetClientName(client, name, size))
    {
        strcopy(name, size, "?");
    }
}

// ---- Votes ------------------------------------------------------------------------

// One vote menu is for everybody, so its title and its Yes and No are put in
// each player's language while it is drawn (MenuAction_Display and
// MenuAction_DisplayItem). Yes is the first item.
void SetAotVoteTitle(any panel, const char[] title)
{
    view_as<Panel>(panel).SetTitle(title);
}

int DrawAotYesNo(int client, int item)
{
    char text[64];
    if (item == 0)
    {
        AotText(client, text, sizeof(text), "Yes");
    }
    else
    {
        AotText(client, text, sizeof(text), "No");
    }
    return RedrawMenuItem(text);
}
