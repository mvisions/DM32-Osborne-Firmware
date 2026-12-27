/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 *    products derived from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden without the written
 *    permission of the copyright holder. This includes, without limitation, incorporation in a commercial product or
 *    incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, UI: the strings in the current language: the language file's (language.c) or, when it has none (English,
 * a string missing, empty, or the CPS's untranslated "..." placeholder), the built-in English one (text_en.c).
 */

#include <stddef.h>
#include <stdbool.h>
#include <string.h>

#include "language.h"
#include "text.h"

// Untranslated menu labels can be three ASCII dots, a Unicode ellipsis, or that ellipsis mis-decoded as UTF-8.
static bool placeholder(const char *s)
{
    const char *end;
    size_t length;

    if (s == NULL) {
        return true;
    }
    while ((*s == ' ') || (*s == '\t')) {
        s++;
    }
    end = s + strlen(s);
    while ((end > s) && ((end[-1] == ' ') || (end[-1] == '\t'))) {
        end--;
    }
    length = (size_t)(end - s);
    return ((length == 3) && (memcmp(s, "...", 3) == 0)) ||
           ((length == 3) && (memcmp(s, "\xE2\x80\xA6", 3) == 0)) ||
           ((length == 6) && (memcmp(s, "\xC3\xA2\xC2\x80\xC2\xA6", 6) == 0));
}

const char *text(text_id_t id)
{
    const char *s;

    if (id >= TEXT_COUNT) {
        return "?";
    }
    s = language_string((uint16_t)id);
    return ((s != NULL) && (s[0] != '\0') && !placeholder(s)) ? s : text_en[id];
}
