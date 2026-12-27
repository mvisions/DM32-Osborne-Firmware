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

typedef struct {
    const char *code;
    const char *utilities;
    const char *confirm;
    const char *sending;
    const char *fm_only;
    const char *no_channel;
    const char *go_home;
    const char *memorize;
    const char *exit;
    const char *name_required;
    const char *coordinates;
    const char *gps_wait;
    const char *memory_full;
    const char *saved;
    const char *deleted;
    const char *go;
    const char *delete_qm;
    const char *move_to_orient;
    const char *arrived;
    const char *distance;
    const char *bearing;
    const char *distance_to;
} osborne_texts_t;

// The published CPS packs can predate newer menu strings; keep the new SOS and GPS-home screens localized meanwhile.
static const osborne_texts_t osborne_texts[] = {
    {"de", "Werkzeuge", "SOS-Ruf senden?", "Sende SOS auf:", "SOS-Morse erfordert analoges FM",
     "Kein aktiver Sendekanal", "Nach Hause", "Ort speichern", "Beenden", "Namen eingeben", "Koordinaten",
     "Warte auf GPS-Fix", "Speicher voll", "Ort gespeichert", "Ort gel\u00f6scht", "Los", "Diesen Ort l\u00f6schen?",
     "Gehen, um Richtung zu bestimmen", "Ziel erreicht", "Entfernung", "Richtung", "%s: %lu m entfernt"},
    {"en", "Utilities", "Send an SOS call?", "Sending SOS on:", "SOS Morse requires analog FM",
     "No active transmit channel", "Go Home", "Save this location", "Exit", "Enter a name", "Coordinates",
     "Waiting for GPS fix", "Memory full", "Location saved", "Location deleted", "Go", "Delete this location?",
     "Walk to orient the arrow", "You have arrived", "Distance", "Bearing", "%s: %lu metres away"},
    {"es", "Utilidades", "\u00bfEnviar una llamada SOS?", "Enviando SOS por:", "El SOS Morse requiere FM anal\u00f3gica",
     "No hay un canal activo para transmitir", "Ir a casa", "Memorizar aqu\u00ed", "Salir", "Escribe un nombre",
     "Coordenadas", "Esperando se\u00f1al GPS", "Memoria llena", "Lugar guardado", "Lugar eliminado", "Ir",
     "\u00bfBorrar esta ubicaci\u00f3n?", "Camina unos metros para orientar la flecha", "Has llegado", "Distancia",
     "Rumbo", "%s a %lu metros"},
    {"fr", "Utilitaires", "Envoyer un appel SOS ?", "Envoi du SOS sur :", "Le Morse SOS n\u00e9cessite un canal FM analogique",
     "Aucun canal d\u2019\u00e9mission actif", "Rentrer \u00e0 la maison", "M\u00e9moriser ici", "Quitter", "Saisir un nom",
     "Coordonn\u00e9es", "En attente du signal GPS", "M\u00e9moire pleine", "Lieu m\u00e9moris\u00e9", "Lieu supprim\u00e9",
     "Y aller", "Supprimer ce lieu ?", "Marchez pour orienter la fl\u00e8che", "Vous \u00eates arriv\u00e9", "Distance",
     "Cap", "%s : \u00e0 %lu m\u00e8tres"},
    {"it", "Utilit\u00e0", "Inviare una chiamata SOS?", "Invio SOS su:", "Il Morse SOS richiede un canale FM analogico",
     "Nessun canale di trasmissione attivo", "Torna a casa", "Memorizza qui", "Esci", "Inserisci un nome",
     "Coordinate", "In attesa del segnale GPS", "Memoria piena", "Posizione salvata", "Posizione eliminata",
     "Vai", "Eliminare questa posizione?", "Cammina per orientare la freccia", "Sei arrivato", "Distanza",
     "Direzione", "%s: a %lu metri"},
    {"ru", "\u0423\u0442\u0438\u043b\u0438\u0442\u044b", "\u041e\u0442\u043f\u0440\u0430\u0432\u0438\u0442\u044c \u0432\u044b\u0437\u043e\u0432 SOS?",
     "\u041f\u0435\u0440\u0435\u0434\u0430\u0447\u0430 SOS \u043d\u0430:", "\u0414\u043b\u044f SOS \u043f\u043e \u041c\u043e\u0440\u0437\u0435 \u043d\u0443\u0436\u0435\u043d \u0430\u043d\u0430\u043b\u043e\u0433\u043e\u0432\u044b\u0439 FM-\u043a\u0430\u043d\u0430\u043b",
     "\u041d\u0435\u0442 \u0430\u043a\u0442\u0438\u0432\u043d\u043e\u0433\u043e \u043a\u0430\u043d\u0430\u043b\u0430 \u043f\u0435\u0440\u0435\u0434\u0430\u0447\u0438", "\u0414\u043e\u043c\u043e\u0439", "\u0421\u043e\u0445\u0440\u0430\u043d\u0438\u0442\u044c \u043c\u0435\u0441\u0442\u043e", "\u0412\u044b\u0445\u043e\u0434", "\u0412\u0432\u0435\u0434\u0438\u0442\u0435 \u0438\u043c\u044f",
     "\u041a\u043e\u043e\u0440\u0434\u0438\u043d\u0430\u0442\u044b", "\u041e\u0436\u0438\u0434\u0430\u043d\u0438\u0435 GPS", "\u041f\u0430\u043c\u044f\u0442\u044c \u0437\u0430\u043f\u043e\u043b\u043d\u0435\u043d\u0430", "\u041c\u0435\u0441\u0442\u043e \u0441\u043e\u0445\u0440\u0430\u043d\u0435\u043d\u043e", "\u041c\u0435\u0441\u0442\u043e \u0443\u0434\u0430\u043b\u0435\u043d\u043e", "\u0418\u0434\u0442\u0438", "\u0423\u0434\u0430\u043b\u0438\u0442\u044c \u044d\u0442\u043e \u043c\u0435\u0441\u0442\u043e?",
     "\u0418\u0434\u0438\u0442\u0435, \u0447\u0442\u043e\u0431\u044b \u043e\u043f\u0440\u0435\u0434\u0435\u043b\u0438\u0442\u044c \u043d\u0430\u043f\u0440\u0430\u0432\u043b\u0435\u043d\u0438\u0435", "\u0412\u044b \u043f\u0440\u0438\u0431\u044b\u043b\u0438", "\u0420\u0430\u0441\u0441\u0442\u043e\u044f\u043d\u0438\u0435", "\u0410\u0437\u0438\u043c\u0443\u0442", "%s: %lu \u043c"},
    {"tr", "Ara\u00e7lar", "SOS \u00e7a\u011fr\u0131s\u0131 g\u00f6nderilsin mi?", "SOS g\u00f6nderiliyor:", "Mors SOS i\u00e7in analog FM kanal\u0131 gerekir",
     "Etkin bir g\u00f6nderim kanal\u0131 yok", "Eve git", "Konumu kaydet", "\u00c7\u0131k\u0131\u015f", "Bir ad girin",
     "Koordinatlar", "GPS sinyali bekleniyor", "Bellek dolu", "Konum kaydedildi", "Konum silindi", "Git",
     "Bu konum silinsin mi?", "Y\u00f6n\u00fc bulmak i\u00e7in y\u00fcr\u00fcy\u00fcn", "Hedefe ula\u015ft\u0131n\u0131z", "Mesafe",
     "Y\u00f6n", "%s: %lu m uzakta"},
    {"zh", "\u5de5\u5177", "\u53d1\u9001 SOS \u547c\u53eb\uff1f", "\u6b63\u5728\u6b64\u9891\u7387\u53d1\u9001 SOS\uff1a", "\u53d1\u9001\u6469\u5c14\u65af SOS \u9700\u8981\u6a21\u62df FM \u9891\u9053",
     "\u6ca1\u6709\u53ef\u7528\u7684\u53d1\u5c04\u9891\u9053", "\u56de\u5bb6", "\u4fdd\u5b58\u6b64\u5730\u70b9", "\u9000\u51fa", "\u8bf7\u8f93\u5165\u540d\u79f0",
     "\u5750\u6807", "\u7b49\u5f85 GPS \u5b9a\u4f4d", "\u5185\u5b58\u5df2\u6ee1", "\u5730\u70b9\u5df2\u4fdd\u5b58", "\u5730\u70b9\u5df2\u5220\u9664", "\u524d\u5f80",
     "\u5220\u9664\u6b64\u5730\u70b9\uff1f", "\u79fb\u52a8\u4ee5\u6821\u51c6\u65b9\u5411", "\u5df2\u5230\u8fbe", "\u8ddd\u79bb", "\u65b9\u4f4d", "%s\uff1a%lu \u7c73"},
};

static const char *sos_language_text(text_id_t id)
{
    const char *code = language_code(language_get());

    bool utilities = (id == TEXT_UTILITIES) || (id == TEXT_GO_HOME) ||
                    ((id >= TEXT_SOS_CONFIRM) && (id <= TEXT_SOS_NO_CHANNEL)) ||
                    ((id >= TEXT_HOME_MEMORIZE) && (id <= TEXT_HOME_DISTANCE_TO));

    if (!code || !utilities) {
        return NULL;
    }
    for (size_t i = 0; i < (sizeof(osborne_texts) / sizeof(osborne_texts[0])); i++) {
        if (strcmp(code, osborne_texts[i].code) == 0) {
            switch (id) {
                case TEXT_UTILITIES: return osborne_texts[i].utilities;
                case TEXT_SOS_CONFIRM: return osborne_texts[i].confirm;
                case TEXT_SOS_SENDING: return osborne_texts[i].sending;
                case TEXT_SOS_FM_ONLY: return osborne_texts[i].fm_only;
                case TEXT_SOS_NO_CHANNEL: return osborne_texts[i].no_channel;
                case TEXT_GO_HOME: return osborne_texts[i].go_home;
                case TEXT_HOME_MEMORIZE: return osborne_texts[i].memorize;
                case TEXT_HOME_EXIT: return osborne_texts[i].exit;
                case TEXT_HOME_NAME_REQUIRED: return osborne_texts[i].name_required;
                case TEXT_HOME_COORDINATES: return osborne_texts[i].coordinates;
                case TEXT_HOME_GPS_WAIT: return osborne_texts[i].gps_wait;
                case TEXT_HOME_MEMORY_FULL: return osborne_texts[i].memory_full;
                case TEXT_HOME_SAVED: return osborne_texts[i].saved;
                case TEXT_HOME_DELETED: return osborne_texts[i].deleted;
                case TEXT_HOME_GO: return osborne_texts[i].go;
                case TEXT_HOME_DELETE_QM: return osborne_texts[i].delete_qm;
                case TEXT_HOME_MOVE_TO_ORIENT: return osborne_texts[i].move_to_orient;
                case TEXT_HOME_ARRIVED: return osborne_texts[i].arrived;
                case TEXT_HOME_DISTANCE: return osborne_texts[i].distance;
                case TEXT_HOME_BEARING: return osborne_texts[i].bearing;
                case TEXT_HOME_DISTANCE_TO: return osborne_texts[i].distance_to;
                default: return NULL;
            }
        }
    }
    return NULL;
}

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
    if ((s != NULL) && (s[0] != '\0') && !placeholder(s)) {
        return s;
    }
    s = sos_language_text(id);
    return s ? s : text_en[id];
}
