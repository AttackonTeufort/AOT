// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2020-2026 Attack on Teufort contributors
#if defined _AOT_INI_INCLUDED
    #endinput
#endif
#define _AOT_INI_INCLUDED

// AOT: reading an INI file. AOT's map files are INI files (map_file.inc).
// Included from aot.sp.
//
//   ; a comment (also // and, on a line of its own, #)
//   key = value   ; a comment after a value: ";" or "//" after a space
//   [section]
//   key = value
//
// A key may come back any number of times in a section, and a section may be
// opened again further down. Section names are kept in lower case; keys and
// values are kept as written.

// The longest section name, key, value and line AOT reads, plus one for the
// end of the string. tools/map-files.ts has the same limits.
#define AOT_INI_SECTION 32
#define AOT_INI_KEY 64
#define AOT_INI_VALUE 192
#define AOT_INI_LINE 1024
// The longest line, in bytes without its line end.
#define AOT_INI_MAX_LINE 1000

// One "key = value" line.
enum struct AotIniLine
{
    char section[AOT_INI_SECTION];
    char key[AOT_INI_KEY];
    char value[AOT_INI_VALUE];
    // The line of the file, from 1.
    int number;
    // The line is neither a comment, a [section] nor "key = value"; value
    // then holds the line as written.
    bool bad;
    // The line, its key or its value is longer than AOT reads; it is bad too.
    bool tooLong;
}

// The bytes of a piece of a line, without its line end.
int AotIniLineLength(const char[] text)
{
    int length = strlen(text);
    while (length > 0 && (text[length - 1] == '\n' || text[length - 1] == '\r'))
    {
        length--;
    }
    return length;
}

// Gets a line of the file ready to read: skips the byte order mark Notepad
// puts before the first line, trims it and cuts a comment off its end.
// Returns where the line starts in text, or -1 for a blank or comment line.
int PrepareAotIniLine(char[] text, bool firstLine)
{
    int start = (firstLine && (text[0] & 0xFF) == 0xEF && (text[1] & 0xFF) == 0xBB && (text[2] & 0xFF) == 0xBF) ? 3 : 0;
    TrimString(text[start]);
    if (text[start] == '\0' || text[start] == ';' || text[start] == '#' || (text[start] == '/' && text[start + 1] == '/'))
    {
        return -1;
    }
    StripAotIniComment(text[start]);
    TrimString(text[start]);
    return start;
}

// Whether a prepared line is a [section] line; section then gets its name,
// trimmed and in lower case.
bool ReadAotIniSection(const char[] line, char[] section, int maxlen)
{
    int length = strlen(line);
    if (line[0] != '[' || length <= 2 || line[length - 1] != ']')
    {
        return false;
    }
    strcopy(section, maxlen, line[1]);
    int end = strlen(section);
    if (end > 0 && section[end - 1] == ']')
    {
        section[end - 1] = '\0';
    }
    TrimString(section);
    LowerAotString(section);
    return true;
}

// Takes one pair of double quotes off a value: "a b" is a b. A lone " stays.
void StripAotIniQuotes(char[] value)
{
    int length = strlen(value);
    if (length >= 2 && value[0] == '"' && value[length - 1] == '"')
    {
        value[length - 1] = '\0';
        strcopy(value, length, value[1]);
    }
}

// Cuts a comment off the end of a line: ";" or "//" after a space.
void StripAotIniComment(char[] line)
{
    for (int index = 1; line[index] != '\0'; index++)
    {
        if (line[index - 1] != ' ' && line[index - 1] != '\t')
        {
            continue;
        }
        if (line[index] == ';' || (line[index] == '/' && line[index + 1] == '/'))
        {
            line[index] = '\0';
            return;
        }
    }
}

// The lines of an INI file, in the order of the file (AotIniLine), or null
// when the file is not there. path is a full path, as BuildPath makes it.
ArrayList ReadAotIni(const char[] path)
{
    File file = OpenFile(path, "r");
    if (file == null)
    {
        return null;
    }
    ArrayList lines = new ArrayList(sizeof(AotIniLine));
    char section[AOT_INI_SECTION];
    char text[AOT_INI_LINE];
    char rest[AOT_INI_LINE];
    int number;
    while (!file.EndOfFile() && file.ReadLine(text, sizeof(text)))
    {
        number++;
        // ReadLine stops at the end of the buffer: a longer line comes in
        // pieces. The rest is skipped and the line counts once, as too long.
        int length = AotIniLineLength(text);
        int got = strlen(text);
        bool whole = got < sizeof(text) - 1 || text[got - 1] == '\n';
        while (!whole && !file.EndOfFile() && file.ReadLine(rest, sizeof(rest)))
        {
            length += AotIniLineLength(rest);
            got = strlen(rest);
            whole = got == 0 || rest[got - 1] == '\n';
        }
        if (number == 1 && (text[0] & 0xFF) == 0xEF && (text[1] & 0xFF) == 0xBB && (text[2] & 0xFF) == 0xBF)
        {
            length -= 3;
        }
        // A comment may be as long as it likes.
        bool tooLong = length > AOT_INI_MAX_LINE;
        int start = PrepareAotIniLine(text, number == 1);
        if (start == -1)
        {
            continue;
        }
        if (!tooLong && ReadAotIniSection(text[start], section, sizeof(section)))
        {
            continue;
        }
        AotIniLine line;
        strcopy(line.section, sizeof(line.section), section);
        line.number = number;
        int equals = FindCharInString(text[start], '=');
        if (tooLong || equals <= 0)
        {
            line.bad = true;
            line.tooLong = tooLong;
            strcopy(line.value, sizeof(line.value), text[start]);
        }
        else
        {
            text[start + equals] = '\0';
            TrimString(text[start]);
            TrimString(text[start + equals + 1]);
            line.tooLong = strlen(text[start]) >= AOT_INI_KEY || strlen(text[start + equals + 1]) >= AOT_INI_VALUE;
            strcopy(line.key, sizeof(line.key), text[start]);
            strcopy(line.value, sizeof(line.value), text[start + equals + 1]);
            StripAotIniQuotes(line.value);
            line.bad = line.tooLong || line.key[0] == '\0';
        }
        lines.PushArray(line);
    }
    delete file;
    return lines;
}
