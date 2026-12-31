//
//  ConvertTool.cpp
//  OpenKey
//
//  Created by Tuyen on 9/4/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//
#include <algorithm>
#include <locale>
#include <codecvt>
#include "ConvertTool.h"
#include "Engine.h"
#include <iostream>
#include <memory.h>
#include <wctype.h>

//option
bool convertToolDontAlertWhenCompleted = false;
bool convertToolToAllCaps = false;
bool convertToolToAllNonCaps = false;
bool convertToolToCapsFirstLetter = false;
bool convertToolToCapsEachWord = false;
bool convertToolRemoveMark = false;
Uint8 convertToolFromCode = 0;
Uint8 convertToolToCode = 0;
int convertToolHotKey = 0;

static vector<Uint8> _breakCode = {'.', '?', '!'};

//TCVN3 has one code for a capital and a small letter with a tone (the font makes the difference): it is a capital when the other letters of
//its word are, at least two of them.
static bool isInCapitalWord(const wstring& data, size_t at) {
    int capitals = 0;
    size_t first = at, last = at;
    while (first > 0 && !iswspace(data[first - 1]))
        first--;
    while (last + 1 < data.size() && !iswspace(data[last + 1]))
        last++;
    for (size_t i = first; i <= last; i++) {
        if (data[i] >= 'a' && data[i] <= 'z')
            return false;
        if (data[i] >= 'A' && data[i] <= 'Z')
            capitals++;
    }
    return capitals >= 2;
}

static bool findKeyCode(const Uint32& charCode, const Uint8& code, int& j, int& k) {
    //find character which has tone/mark
    for (map<Uint32, vector<Uint16>>::iterator it = _codeTable[code].begin(); it != _codeTable[code].end(); ++it) {
        for (int z = 0; z < it->second.size(); z++) {
            if (charCode == it->second[z]) {
                j = it->first;
                k = z;
                return true;
            }//end if
        }
    }
    return false;
}

static Uint16 getUnicodeCompoundMarkIndex(const Uint16& mark) {
    for (int i = 0; i < 5; i++) {
        if (mark == _unicodeCompoundMark[i]) {
            return ((i + 1) << 13);
        }
    }
    return 0;
}

string convertUtil(const string& sourceString) {
    wstring data = utf8ToWideString(sourceString);
    Uint16 t = 0, target;
    int j = 0, k = 0, p;
    vector<wchar_t> _temp;
    bool hasBreak = false;
    bool shouldUpperCase = false;
    //nothing was chosen about the case: every letter keeps its own
    const bool keepCase = !convertToolToAllCaps && !convertToolToAllNonCaps && !convertToolToCapsFirstLetter && !convertToolToCapsEachWord;
    if (convertToolToCapsFirstLetter || convertToolToCapsEachWord)
        shouldUpperCase = true;
    if (convertToolToAllNonCaps)
        shouldUpperCase = false;
    
    for (size_t i = 0; i < data.size(); i++) {
        //a letter and its mark in two characters
        p = 0;
        if (i + 1 < data.size()) {
            if (convertToolFromCode == 2 || convertToolFromCode == 4) { //VNI, 1258
                t = (Uint16)data[i] | (data[i+1] << 8);
                p = 1;
            } else if (convertToolFromCode == 3) { //Unicode Compound
                target = getUnicodeCompoundMarkIndex(data[i+1]);
                if (target > 0) {
                    t = (Uint16)data[i] | target;
                    p = 1;
                }
            }
        }
        bool found = p == 1 && findKeyCode(t, convertToolFromCode, j, k);
        if (!found) { //a letter in one character
            p = 0;
            t = (Uint16)data[i];
            found = findKeyCode(t, convertToolFromCode, j, k);
        }
        
        if (found) {
            const vector<Uint16>& source = _codeTable[convertToolFromCode][j];
            bool capital = k % 2 == 0; //the tables hold each capital before its small letter
            if (capital && source[k] == source[k + 1])
                capital = isInCapitalWord(data, i);
            i += p;
            if (!keepCase)
                capital = convertToolToAllCaps || shouldUpperCase;
            shouldUpperCase = false;
            hasBreak = false;
            
            //remove mark/tone
            if (convertToolRemoveMark) {
                target = keyCodeToCharacter((Uint8)j);
                _temp.push_back(capital ? towupper(target) : target);
                continue;
            }
            
            target = _codeTable[convertToolToCode][j][capital ? k & ~1 : k | 1];
            if ((convertToolToCode == 2 || convertToolToCode == 4) && HIBYTE(target) > 32) { //VNI, VN Locale 1258
                _temp.push_back((Uint8)target);
                _temp.push_back(target >> 8);
            } else if (convertToolToCode == 3 && (target >> 13) > 0) { //Unicode Compound
                _temp.push_back(target & 0x1FFF);
                _temp.push_back(_unicodeCompoundMark[(target >> 13) - 1]);
            } else {
                _temp.push_back(target);
            }
            continue;
        }
        
        //if dont find => normal char
        if (convertToolToAllCaps || shouldUpperCase)
            _temp.push_back(towupper(data[i]));
        else if (keepCase)
            _temp.push_back(data[i]);
        else
            _temp.push_back(towlower(data[i]));
        
        if (t == '\n' || (hasBreak && t == ' ')) {
            if (convertToolToCapsFirstLetter || convertToolToCapsEachWord)
                shouldUpperCase = true;
        } else if (t == ' ' && convertToolToCapsEachWord) {
            shouldUpperCase = true;
        } else if (std::find(_breakCode.begin(), _breakCode.end(), t) != _breakCode.end()) {
            hasBreak = true;
        } else {
            shouldUpperCase = false;
            hasBreak = false;
        }
    }
    _temp.push_back(0);
    wstring str(_temp.begin(), _temp.end());
    return wideStringToUtf8(str);
}

