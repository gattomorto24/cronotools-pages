#include "utilities.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <regex.h>
#include <stdint.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

#ifdef __ANDROID__
#include <jni.h>
static JavaVM *crypto_vm;

void ct_set_java_vm(JavaVM *vm) { crypto_vm = vm; }

static JNIEnv *current_jni_env(int *attached) {
    JNIEnv *env = NULL;
    *attached = 0;
    if (crypto_vm == NULL) return NULL;
    jint status = (*crypto_vm)->GetEnv(crypto_vm, (void **)&env, JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if ((*crypto_vm)->AttachCurrentThread(crypto_vm, &env, NULL) != JNI_OK) return NULL;
        *attached = 1;
    } else if (status != JNI_OK) return NULL;
    return env;
}

static void release_jni_env(int attached) {
    if (attached && crypto_vm != NULL) (*crypto_vm)->DetachCurrentThread(crypto_vm);
}

static int java_digest(const char *algorithm, const char *input, char *out, size_t cap) {
    int attached;
    JNIEnv *env = current_jni_env(&attached);
    if (env == NULL) return 0;
    jclass cls = (*env)->FindClass(env, "java/security/MessageDigest");
    jmethodID get_instance = cls ? (*env)->GetStaticMethodID(env, cls, "getInstance", "(Ljava/lang/String;)Ljava/security/MessageDigest;") : NULL;
    jmethodID update = cls ? (*env)->GetMethodID(env, cls, "update", "([B)V") : NULL;
    jmethodID digest = cls ? (*env)->GetMethodID(env, cls, "digest", "()[B") : NULL;
    jstring name = (*env)->NewStringUTF(env, algorithm);
    jobject md = get_instance && name ? (*env)->CallStaticObjectMethod(env, cls, get_instance, name) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); md = NULL; }
    jbyteArray bytes = (*env)->NewByteArray(env, (jsize)strlen(input));
    if (bytes != NULL) (*env)->SetByteArrayRegion(env, bytes, 0, (jsize)strlen(input), (const jbyte *)input);
    if (md && bytes && update) (*env)->CallVoidMethod(env, md, update, bytes);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); digest = NULL; }
    jbyteArray hash = md && digest ? (jbyteArray)(*env)->CallObjectMethod(env, md, digest) : NULL;
    int okay = 0;
    if (hash != NULL && !(*env)->ExceptionCheck(env)) {
        jsize n = (*env)->GetArrayLength(env, hash);
        if ((size_t)n * 2 + 1 <= cap) {
            jbyte raw[64];
            if (n <= (jsize)sizeof(raw)) {
                (*env)->GetByteArrayRegion(env, hash, 0, n, raw);
                static const char hex[] = "0123456789abcdef";
                size_t at = 0;
                for (jsize i = 0; i < n; ++i) {
                    unsigned char value = (unsigned char)raw[i];
                    out[at++] = hex[value >> 4]; out[at++] = hex[value & 15];
                }
                out[at] = '\0'; okay = 1;
            }
        }
    }
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (hash) (*env)->DeleteLocalRef(env, hash);
    if (bytes) (*env)->DeleteLocalRef(env, bytes);
    if (md) (*env)->DeleteLocalRef(env, md);
    if (name) (*env)->DeleteLocalRef(env, name);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    release_jni_env(attached);
    return okay;
}

static int java_hmac_sha1(const unsigned char *key, size_t key_len, const unsigned char message[8], unsigned char output[20]) {
    int attached;
    JNIEnv *env = current_jni_env(&attached);
    if (env == NULL) return 0;
    jclass mac_class = (*env)->FindClass(env, "javax/crypto/Mac");
    jclass key_class = (*env)->FindClass(env, "javax/crypto/spec/SecretKeySpec");
    jmethodID get_instance = mac_class ? (*env)->GetStaticMethodID(env, mac_class, "getInstance", "(Ljava/lang/String;)Ljavax/crypto/Mac;") : NULL;
    jmethodID constructor = key_class ? (*env)->GetMethodID(env, key_class, "<init>", "([BLjava/lang/String;)V") : NULL;
    jmethodID init = mac_class ? (*env)->GetMethodID(env, mac_class, "init", "(Ljava/security/Key;)V") : NULL;
    jmethodID do_final = mac_class ? (*env)->GetMethodID(env, mac_class, "doFinal", "([B)[B") : NULL;
    jstring algorithm = (*env)->NewStringUTF(env, "HmacSHA1");
    jbyteArray key_bytes = (*env)->NewByteArray(env, (jsize)key_len);
    jbyteArray message_bytes = (*env)->NewByteArray(env, 8);
    if (key_bytes) (*env)->SetByteArrayRegion(env, key_bytes, 0, (jsize)key_len, (const jbyte *)key);
    if (message_bytes) (*env)->SetByteArrayRegion(env, message_bytes, 0, 8, (const jbyte *)message);
    jobject mac = get_instance && algorithm ? (*env)->CallStaticObjectMethod(env, mac_class, get_instance, algorithm) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); mac = NULL; }
    jobject secret = constructor && key_bytes && algorithm ? (*env)->NewObject(env, key_class, constructor, key_bytes, algorithm) : NULL;
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); secret = NULL; }
    if (mac && secret && init) (*env)->CallVoidMethod(env, mac, init, secret);
    if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); do_final = NULL; }
    jbyteArray result = mac && message_bytes && do_final ? (jbyteArray)(*env)->CallObjectMethod(env, mac, do_final, message_bytes) : NULL;
    int okay = result != NULL && (*env)->GetArrayLength(env, result) == 20 && !(*env)->ExceptionCheck(env);
    if (okay) (*env)->GetByteArrayRegion(env, result, 0, 20, (jbyte *)output);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (result) (*env)->DeleteLocalRef(env, result);
    if (secret) (*env)->DeleteLocalRef(env, secret);
    if (mac) (*env)->DeleteLocalRef(env, mac);
    if (message_bytes) (*env)->DeleteLocalRef(env, message_bytes);
    if (key_bytes) (*env)->DeleteLocalRef(env, key_bytes);
    if (algorithm) (*env)->DeleteLocalRef(env, algorithm);
    if (key_class) (*env)->DeleteLocalRef(env, key_class);
    if (mac_class) (*env)->DeleteLocalRef(env, mac_class);
    release_jni_env(attached);
    return okay;
}
#endif

typedef struct {
    const char *name;
    int category;
    int first_tool;
    int tool_count;
} FamilyDef;

static const char *const categories[] = {
    "Testo", "Scrittura", "Web e codifica", "Sviluppo", "Numeri e calcoli",
    "Date e tempo", "Colori", "Codici e testo", "Sicurezza e casualita",
    "Dati strutturati"
};

static const FamilyDef families[] = {
    {"Trasforma testo", 0, 0, 10},
    {"Analisi del testo", 1, 10, 4},
    {"Formato e stile", 1, 14, 6},
    {"Codifica Base64", 2, 20, 2},
    {"Codifica URL", 2, 22, 2},
    {"Entita HTML e XML", 2, 24, 4},
    {"Formatta JSON", 2, 28, 2},
    {"Strumenti JSON", 3, 30, 4},
    {"Conversioni CSV", 3, 34, 3},
    {"Formatta CSS", 3, 37, 2},
    {"Tester regex", 3, 39, 1},
    {"Calcoli e numeri", 4, 40, 10},
    {"Date e tempo", 5, 50, 10},
    {"Strumenti colore", 6, 60, 10},
    {"Codifica testo", 7, 70, 7},
    {"Cifrari classici", 7, 77, 2},
    {"Analizza URL", 7, 79, 1},
    {"Calcola hash", 8, 80, 4},
    {"Password", 8, 84, 2},
    {"Generatore casuale", 8, 86, 3},
    {"Codice autenticatore TOTP", 8, 89, 1},
    {"Strumenti CSV", 9, 90, 3},
    {"Strumenti dati JSON", 9, 93, 7}
};

static const char *const tool_names[] = {
    "Maiuscolo", "Minuscolo", "Iniziali maiuscole", "Inverti testo",
    "Pulisci righe", "Compatta spazi", "Rimuovi righe vuote", "Ordina righe",
    "Righe uniche", "Numera righe",
    "Conta caratteri", "Conta parole", "Conta frasi", "Tempo di lettura",
    "Stile frase", "Maiuscole alternate", "Rimuovi accenti", "camelCase",
    "snake_case", "kebab-case",
    "Testo in Base64", "Base64 in testo", "Codifica URL", "Decodifica URL",
    "Proteggi HTML", "Decodifica entita HTML", "Proteggi XML",
    "Decodifica entita XML", "Formatta JSON", "Compatta JSON",
    "Verifica JSON", "Leggi valore JSON", "Rimuovi duplicati JSON",
    "Ordina chiavi JSON", "JSON in CSV", "CSV in JSON", "Trasponi CSV",
    "Compatta CSS", "Formatta CSS", "Prova espressione regolare",
    "Calcolatrice", "Calcola percentuale", "Variazione percentuale",
    "Media aritmetica", "Mediana", "Deviazione standard", "Minimo e massimo",
    "Verifica numero primo", "MCD e mcm", "Converti base numerica",
    "Timestamp in data", "Data in timestamp", "Differenza tra date",
    "Aggiungi giorni", "Aggiungi mesi", "Calcola eta", "Giorni lavorativi",
    "Numero settimana ISO", "Conto alla rovescia", "Formatta durata",
    "HEX in RGB", "RGB in HEX", "RGB in HSL", "HSL in RGB",
    "Colore complementare", "Inverti colore", "Miscela colori",
    "Rapporto di contrasto", "Palette cromatica", "Schiarisci o scurisci",
    "Testo in Morse", "Morse in testo", "Testo in binario",
    "Binario in testo", "Testo in esadecimale", "Esadecimale in testo",
    "Ispeziona caratteri Unicode", "ROT13", "Cifrario di Cesare",
    "Analizza URL", "Hash SHA-1", "Hash SHA-256", "Hash SHA-384",
    "Hash SHA-512", "Genera password", "Stima robustezza password",
    "Intero casuale sicuro", "Byte casuali", "Genera UUID", "Codice TOTP",
    "CSV in TSV", "TSV in CSV", "Riepilogo CSV", "Appiattisci JSON",
    "Valori unici JSON", "Ordina array JSON", "Dividi array JSON",
    "Chiavi-valori in JSON", "Elenca chiavi JSON", "Ispeziona tipo JSON"
};

static const size_t tool_count = sizeof(tool_names) / sizeof(tool_names[0]);
static CtTool tool_cache[100];
static int cache_ready;

static int fail(char *out, size_t cap, const char *message) {
    if (out != NULL && cap > 0) snprintf(out, cap, "%s", message);
    return 0;
}

static int result(char *out, size_t cap, const char *text) {
    if (out == NULL || cap == 0) return 0;
    if (snprintf(out, cap, "%s", text ? text : "") >= (int)cap)
        return fail(out, cap, "Risultato troppo lungo.");
    return 1;
}

static int resultf(char *out, size_t cap, const char *format, ...) {
    va_list args;
    va_start(args, format);
    int n = vsnprintf(out, cap, format, args);
    va_end(args);
    return n >= 0 && (size_t)n < cap;
}

static int require_input(const char *input, char *out, size_t cap) {
    if (input == NULL || input[0] == '\0') return fail(out, cap, "Inserisci un valore prima di procedere.");
    return 1;
}

static void trim(char *text) {
    size_t n = strlen(text);
    size_t start = 0;
    while (start < n && isspace((unsigned char)text[start])) start++;
    while (n > start && isspace((unsigned char)text[n - 1])) n--;
    if (start > 0) memmove(text, text + start, n - start);
    text[n - start] = '\0';
}

static int parse_double(const char *s, double *value) {
    char *end;
    errno = 0;
    *value = strtod(s, &end);
    while (isspace((unsigned char)*end)) end++;
    return end != s && *end == '\0' && errno != ERANGE && isfinite(*value);
}

static int parse_pair(const char *input, char *a, size_t as, char *b, size_t bs) {
    const char *newline = strchr(input, '\n');
    if (!newline || newline == input || newline[1] == '\0') return 0;
    size_t first = (size_t)(newline - input);
    if (first >= as || strlen(newline + 1) >= bs) return 0;
    memcpy(a, input, first);
    a[first] = '\0';
    snprintf(b, bs, "%s", newline + 1);
    trim(a);
    trim(b);
    return a[0] != '\0' && b[0] != '\0';
}

static int append(char *out, size_t cap, size_t *used, const char *text, size_t n) {
    if (*used + n >= cap) return 0;
    memcpy(out + *used, text, n);
    *used += n;
    out[*used] = '\0';
    return 1;
}

static int split_lines(const char *input, char lines[][512], int max_lines) {
    int count = 0;
    const char *p = input;
    while (*p && count < max_lines) {
        const char *end = strchr(p, '\n');
        size_t n = end ? (size_t)(end - p) : strlen(p);
        if (n && p[n - 1] == '\r') n--;
        if (n > 511) n = 511;
        memcpy(lines[count], p, n);
        lines[count][n] = '\0';
        count++;
        if (!end) break;
        p = end + 1;
    }
    return count;
}

static int parse_numbers(const char *input, double *values, int max_values) {
    char buffer[2048];
    if (strlen(input) >= sizeof(buffer)) return -1;
    snprintf(buffer, sizeof(buffer), "%s", input);
    int count = 0;
    char *p = buffer;
    while (*p) {
        while (*p && (isspace((unsigned char)*p) || *p == ',' || *p == ';')) p++;
        if (!*p) break;
        if (count == max_values) return -1;
        char *end;
        errno = 0;
        double n = strtod(p, &end);
        if (end == p || errno == ERANGE || !isfinite(n)) return -1;
        values[count++] = n;
        p = end;
        if (*p && !isspace((unsigned char)*p) && *p != ',' && *p != ';') return -1;
    }
    return count;
}

static int encode_base64(const unsigned char *src, size_t n, char *out, size_t cap) {
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t at = 0;
    for (size_t i = 0; i < n; i += 3) {
        unsigned value = (unsigned)src[i] << 16;
        if (i + 1 < n) value |= (unsigned)src[i + 1] << 8;
        if (i + 2 < n) value |= src[i + 2];
        char chunk[4] = {
            alphabet[(value >> 18) & 63], alphabet[(value >> 12) & 63],
            i + 1 < n ? alphabet[(value >> 6) & 63] : '=',
            i + 2 < n ? alphabet[value & 63] : '='
        };
        if (!append(out, cap, &at, chunk, 4)) return 0;
    }
    return 1;
}

static int decode_base64(const char *input, unsigned char *out, size_t cap, size_t *length) {
    char clean[8192];
    size_t count = 0, used = 0;
    for (const unsigned char *p = (const unsigned char *)input; *p; ++p) {
        if (isspace(*p)) continue;
        if (count >= sizeof(clean) - 1) return 0;
        clean[count++] = (char)*p;
    }
    clean[count] = '\0';
    if (count == 0 || count % 4 != 0) return 0;
    for (size_t i = 0; i < count; i += 4) {
        unsigned value = 0;
        int pad = 0;
        for (int j = 0; j < 4; ++j) {
            unsigned char c = (unsigned char)clean[i + (size_t)j];
            if (c == '=') {
                if (i + 4 != count || j < 2) return 0;
                pad++;
                value <<= 6;
            } else {
                const char *alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
                const char *at = strchr(alphabet, c);
                if (!at || pad) return 0;
                value = (value << 6) | (unsigned)(at - alphabet);
            }
        }
        int bytes = 3 - pad;
        if (pad > 2 || used + (size_t)bytes > cap) return 0;
        if (bytes > 0) out[used++] = (unsigned char)(value >> 16);
        if (bytes > 1) out[used++] = (unsigned char)(value >> 8);
        if (bytes > 2) out[used++] = (unsigned char)value;
    }
    *length = used;
    return 1;
}

static int url_transform(const char *input, char *out, size_t cap, int decode) {
    static const char hex[] = "0123456789ABCDEF";
    size_t used = 0;
    for (size_t i = 0; input[i]; ++i) {
        unsigned char c = (unsigned char)input[i];
        if (!decode) {
            if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                if (!append(out, cap, &used, (const char *)&input[i], 1)) return 0;
            } else {
                char triplet[] = {'%', hex[c >> 4], hex[c & 15]};
                if (!append(out, cap, &used, triplet, 3)) return 0;
            }
        } else if (c == '+') {
            if (!append(out, cap, &used, " ", 1)) return 0;
        } else if (c == '%') {
            if (!input[i + 1] || !input[i + 2] || !isxdigit((unsigned char)input[i + 1]) || !isxdigit((unsigned char)input[i + 2])) return 0;
            char digits[] = {input[i + 1], input[i + 2], '\0'};
            unsigned long decoded = strtoul(digits, NULL, 16);
            char value = (char)decoded;
            if (!append(out, cap, &used, &value, 1)) return 0;
            i += 2;
        } else if (!append(out, cap, &used, (const char *)&input[i], 1)) return 0;
    }
    return 1;
}

static int escape_markup(const char *input, char *out, size_t cap, int xml) {
    size_t used = 0;
    for (const char *p = input; *p; ++p) {
        const char *rep = NULL;
        if (*p == '&') rep = "&amp;";
        else if (*p == '<') rep = "&lt;";
        else if (*p == '>') rep = "&gt;";
        else if (*p == '"') rep = "&quot;";
        else if (*p == '\'') rep = xml ? "&apos;" : "&#39;";
        if (rep) {
            if (!append(out, cap, &used, rep, strlen(rep))) return 0;
        } else if (!append(out, cap, &used, p, 1)) return 0;
    }
    return 1;
}

static int unescape_markup(const char *input, char *out, size_t cap) {
    static const struct { const char *entity; char value; } entities[] = {
        {"&amp;", '&'}, {"&lt;", '<'}, {"&gt;", '>'}, {"&quot;", '"'},
        {"&apos;", '\''}, {"&#39;", '\''}
    };
    size_t used = 0;
    for (size_t i = 0; input[i];) {
        int found = 0;
        if (input[i] == '&') {
            for (size_t j = 0; j < sizeof(entities) / sizeof(entities[0]); ++j) {
                size_t n = strlen(entities[j].entity);
                if (strncmp(input + i, entities[j].entity, n) == 0) {
                    if (!append(out, cap, &used, &entities[j].value, 1)) return 0;
                    i += n;
                    found = 1;
                    break;
                }
            }
            if (!found && input[i + 1] == '#') return 0;
        }
        if (!found) {
            if (!append(out, cap, &used, input + i, 1)) return 0;
            i++;
        }
    }
    return 1;
}

static int csv_parse(const char *input, char cells[128][512], int *rows, int *cols, char delimiter) {
    int row = 0, col = 0;
    size_t pos = 0;
    int quoted = 0;
    memset(cells, 0, 128 * 512);
    for (size_t i = 0;; ++i) {
        char c = input[i];
        if ((row >= 8 && c != '\0') || col >= 16) return 0;
        if (c == '\0' && i > 0 && (input[i - 1] == '\n' || input[i - 1] == '\r')) break;
        if (quoted) {
            if (c == '"' && input[i + 1] == '"') {
                if (pos >= 511) return 0;
                cells[row * 16 + col][pos++] = '"';
                i++;
            } else if (c == '"') quoted = 0;
            else if (!c) return 0;
            else {
                if (pos >= 511) return 0;
                cells[row * 16 + col][pos++] = c;
            }
        } else if (c == '"' && pos == 0) quoted = 1;
        else if (c == delimiter || c == '\n' || c == '\r' || c == '\0') {
            if (row >= 8 || col >= 15) return 0;
            if (c == delimiter) {
                col++;
                pos = 0;
            } else {
                if (c == '\r' && input[i + 1] == '\n') i++;
                row++;
                if (col + 1 > *cols) *cols = col + 1;
                col = 0;
                pos = 0;
                if (!c) break;
            }
        } else {
            if (pos >= 511) return 0;
            cells[row * 16 + col][pos++] = c;
        }
        if (!c) break;
    }
    *rows = row;
    if (*cols < col + 1) *cols = col + 1;
    return 1;
}

static int csv_write(char cells[128][512], int rows, int cols, char *out, size_t cap, char delimiter) {
    size_t used = 0;
    out[0] = '\0';
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            if (c && !append(out, cap, &used, &delimiter, 1)) return 0;
            const char *cell = cells[r * 16 + c];
            int quote = strchr(cell, delimiter) || strchr(cell, '"') || strchr(cell, '\n');
            if (quote && !append(out, cap, &used, "\"", 1)) return 0;
            for (const char *p = cell; *p; ++p) {
                if (*p == '"' && !append(out, cap, &used, "\"", 1)) return 0;
                if (!append(out, cap, &used, p, 1)) return 0;
            }
            if (quote && !append(out, cap, &used, "\"", 1)) return 0;
        }
        if (r + 1 < rows && !append(out, cap, &used, "\n", 1)) return 0;
    }
    return 1;
}

static int json_pretty(const char *input, char *out, size_t cap, int pretty) {
    size_t used = 0;
    int depth = 0, string = 0, escape = 0;
    out[0] = '\0';
    for (const char *p = input; *p; ++p) {
        char c = *p;
        if (string) {
            if (!append(out, cap, &used, &c, 1)) return 0;
            if (escape) escape = 0;
            else if (c == '\\') escape = 1;
            else if (c == '"') string = 0;
            continue;
        }
        if (isspace((unsigned char)c)) continue;
        if (c == '"') string = 1;
        if (pretty && (c == '{' || c == '[')) {
            if (!append(out, cap, &used, &c, 1)) return 0;
            depth++;
            const char *next = p + 1;
            while (isspace((unsigned char)*next)) next++;
            if (*next && *next != '}' && *next != ']') {
                if (!append(out, cap, &used, "\n", 1)) return 0;
                for (int i = 0; i < depth * 2; ++i) if (!append(out, cap, &used, " ", 1)) return 0;
            }
            continue;
        }
        if (pretty && (c == '}' || c == ']')) {
            depth--;
            if (depth < 0) return 0;
            if (used && out[used - 1] != '{' && out[used - 1] != '[') {
                if (!append(out, cap, &used, "\n", 1)) return 0;
                for (int i = 0; i < depth * 2; ++i) if (!append(out, cap, &used, " ", 1)) return 0;
            }
        }
        if (!append(out, cap, &used, &c, 1)) return 0;
        if (pretty && (c == ',' || c == ':')) {
            if (c == ',') {
                if (!append(out, cap, &used, "\n", 1)) return 0;
                for (int i = 0; i < depth * 2; ++i) if (!append(out, cap, &used, " ", 1)) return 0;
            } else if (!append(out, cap, &used, " ", 1)) return 0;
        }
    }
    return !string && depth == 0;
}

static void json_skip(const char **p) {
    while (isspace((unsigned char)**p)) (*p)++;
}

static int json_string(const char **p) {
    if (**p != '"') return 0;
    (*p)++;
    while (**p) {
        unsigned char c = (unsigned char)*(*p)++;
        if (c == '"') return 1;
        if (c < 0x20) return 0;
        if (c == '\\') {
            if (**p == '\0') return 0;
            c = (unsigned char)*(*p)++;
            if (c == 'u') {
                for (int i = 0; i < 4; ++i) {
                    if (**p == '\0' || !isxdigit((unsigned char)**p)) return 0;
                    (*p)++;
                }
            } else if (strchr("\"\\/bfnrt", c) == NULL) return 0;
        }
    }
    return 0;
}

static int json_value(const char **p, int depth) {
    if (depth > 64) return 0;
    json_skip(p);
    if (**p == '"') return json_string(p);
    if (**p == '{') {
        (*p)++;
        json_skip(p);
        if (**p == '}') { (*p)++; return 1; }
        for (;;) {
            json_skip(p);
            if (!json_string(p)) return 0;
            json_skip(p);
            if (*(*p)++ != ':') return 0;
            if (!json_value(p, depth + 1)) return 0;
            json_skip(p);
            if (**p == '}') { (*p)++; return 1; }
            if (*(*p)++ != ',') return 0;
        }
    }
    if (**p == '[') {
        (*p)++;
        json_skip(p);
        if (**p == ']') { (*p)++; return 1; }
        for (;;) {
            if (!json_value(p, depth + 1)) return 0;
            json_skip(p);
            if (**p == ']') { (*p)++; return 1; }
            if (*(*p)++ != ',') return 0;
        }
    }
    if (strncmp(*p, "true", 4) == 0) { *p += 4; return 1; }
    if (strncmp(*p, "false", 5) == 0) { *p += 5; return 1; }
    if (strncmp(*p, "null", 4) == 0) { *p += 4; return 1; }
    const char *start = *p;
    if (**p == '-') (*p)++;
    if (**p == '0') (*p)++;
    else {
        if (!isdigit((unsigned char)**p)) return 0;
        while (isdigit((unsigned char)**p)) (*p)++;
    }
    if (**p == '.') {
        (*p)++;
        if (!isdigit((unsigned char)**p)) return 0;
        while (isdigit((unsigned char)**p)) (*p)++;
    }
    if (**p == 'e' || **p == 'E') {
        (*p)++;
        if (**p == '+' || **p == '-') (*p)++;
        if (!isdigit((unsigned char)**p)) return 0;
        while (isdigit((unsigned char)**p)) (*p)++;
    }
    return *p != start;
}

static int json_valid(const char *s) {
    const char *p = s;
    if (!json_value(&p, 0)) return 0;
    json_skip(&p);
    return *p == '\0';
}

static int json_copy_string(const char **cursor, char *out, size_t cap) {
    const char *start = *cursor;
    if (!json_string(cursor)) return 0;
    size_t n = (size_t)(*cursor - start);
    if (n < 2 || n - 2 >= cap) return 0;
    memcpy(out, start + 1, n - 2);
    out[n - 2] = '\0';
    return 1;
}

static int json_object_fields(const char *input, char keys[16][128], char values[16][512], int *count) {
    const char *p = input;
    json_skip(&p);
    if (*p++ != '{') return 0;
    json_skip(&p);
    *count = 0;
    if (*p == '}') return 1;
    while (*count < 16) {
        if (!json_copy_string(&p, keys[*count], sizeof(keys[*count]))) return 0;
        json_skip(&p);
        if (*p++ != ':') return 0;
        json_skip(&p);
        const char *start = p;
        if (!json_value(&p, 1)) return 0;
        size_t n = (size_t)(p - start);
        while (n && isspace((unsigned char)start[n - 1])) n--;
        if (n >= sizeof(values[0])) return 0;
        memcpy(values[*count], start, n);
        values[*count][n] = '\0';
        if (values[*count][0] == '"' && n >= 2) {
            memmove(values[*count], values[*count] + 1, n - 2);
            values[*count][n - 2] = '\0';
        }
        (*count)++;
        json_skip(&p);
        if (*p == '}') return 1;
        if (*p++ != ',') return 0;
        json_skip(&p);
    }
    return 0;
}

static int json_array_items(const char *input, char items[128][512], int *count) {
    const char *p = input;
    json_skip(&p);
    if (*p++ != '[') return 0;
    json_skip(&p);
    *count = 0;
    if (*p == ']') return 1;
    while (*count < 128) {
        const char *start = p;
        if (!json_value(&p, 1)) return 0;
        size_t n = (size_t)(p - start);
        if (n >= sizeof(items[0])) return 0;
        memcpy(items[*count], start, n);
        items[*count][n] = '\0';
        (*count)++;
        json_skip(&p);
        if (*p == ']') return 1;
        if (*p++ != ',') return 0;
        json_skip(&p);
    }
    return 0;
}

static int append_json_string(char *out, size_t cap, size_t *used, const char *text) {
    if (!append(out, cap, used, "\"", 1)) return 0;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        char escaped[2] = {'\\', (char)*p};
        if (*p == '"' || *p == '\\') { if (!append(out, cap, used, escaped, 2)) return 0; }
        else if (*p == '\n') { if (!append(out, cap, used, "\\n", 2)) return 0; }
        else if (*p == '\r') { if (!append(out, cap, used, "\\r", 2)) return 0; }
        else if (*p == '\t') { if (!append(out, cap, used, "\\t", 2)) return 0; }
        else if (*p < 0x20) return 0;
        else if (!append(out, cap, used, (const char *)p, 1)) return 0;
    }
    return append(out, cap, used, "\"", 1);
}

static int run_csv(int op, const char *input, char *out, size_t cap) {
    char cells[128][512];
    int rows = 0, cols = 0;
    char delimiter = op == 91 ? '\t' : ',';
    if (op == 34) {
        char records[128][512], keys[16][128], values[16][512], headers[16][128], rows_data[8][16][512];
        int record_count = 0, header_count = 0;
        memset(rows_data, 0, sizeof(rows_data));
        if (!json_array_items(input, records, &record_count) || record_count == 0) return fail(out, cap, "Inserisci un array JSON di oggetti.");
        if (record_count > 8) return fail(out, cap, "Sono supportati fino a 8 record per conversione.");
        for (int r = 0; r < record_count; ++r) {
            int field_count = 0;
            if (!json_object_fields(records[r], keys, values, &field_count)) return fail(out, cap, "La conversione CSV richiede oggetti JSON semplici.");
            for (int f = 0; f < field_count; ++f) {
                int h = 0; while (h < header_count && strcmp(headers[h], keys[f]) != 0) h++;
                if (h == header_count) {
                    if (header_count >= 16) return fail(out, cap, "Troppi campi JSON.");
                    snprintf(headers[header_count++], sizeof(headers[0]), "%s", keys[f]);
                }
                snprintf(rows_data[r][h], sizeof(rows_data[r][h]), "%s", values[f]);
            }
        }
        int csv_rows = record_count + 1;
        for (int h = 0; h < header_count; ++h) snprintf(cells[h], sizeof(cells[h]), "%s", headers[h]);
        for (int r = 0; r < record_count; ++r) for (int h = 0; h < header_count; ++h)
            snprintf(cells[(r + 1) * 16 + h], sizeof(cells[0]), "%s", rows_data[r][h]);
        return csv_write(cells, csv_rows, header_count, out, cap, ',') ? 1 : fail(out, cap, "Risultato CSV troppo lungo.");
    }
    if (op == 35 || op == 36 || op == 90 || op == 91 || op == 92) {
        if (!csv_parse(input, cells, &rows, &cols, delimiter)) return fail(out, cap, "CSV non valido o troppo grande.");
    } else return 0;
    if (op == 90 || op == 91) {
        char target = op == 90 ? '\t' : ',';
        return csv_write(cells, rows, cols, out, cap, target) ? 1 : fail(out, cap, "Risultato CSV troppo lungo.");
    }
    if (op == 92) {
        size_t used = 0;
        if (!resultf(out, cap, "Righe dati: %d\nColonne: %d", rows > 0 ? rows - 1 : 0, cols)) return 0;
        used = strlen(out);
        for (int c = 0; c < cols; ++c) {
            int filled = 0, unique = 0;
            for (int r = 1; r < rows; ++r) {
                const char *value = cells[r * 16 + c];
                if (!*value) continue;
                filled++;
                int seen = 0;
                for (int prior = 1; prior < r; ++prior) if (strcmp(value, cells[prior * 16 + c]) == 0) seen = 1;
                if (!seen) unique++;
            }
            if (!append(out, cap, &used, "\n", 1) ||
                !append(out, cap, &used, cells[c], strlen(cells[c])) ||
                !resultf(out + used, cap - used, ": %d celle piene, %d valori distinti", filled, unique)) return fail(out, cap, "Riepilogo troppo lungo.");
            used = strlen(out);
        }
        return 1;
    }
    if (op == 36) {
        char transposed[128][512];
        memset(transposed, 0, sizeof(transposed));
        for (int r = 0; r < rows; ++r) for (int c = 0; c < cols; ++c)
            snprintf(transposed[c * 16 + r], sizeof(transposed[0]), "%s", cells[r * 16 + c]);
        return csv_write(transposed, cols, rows, out, cap, ',') ? 1 : fail(out, cap, "Risultato CSV troppo lungo.");
    }
    if (op == 35) {
        if (rows < 2) return fail(out, cap, "Servono intestazioni e almeno una riga di dati.");
        size_t used = 0;
        if (!append(out, cap, &used, "[", 1)) return fail(out, cap, "Risultato troppo lungo.");
        for (int r = 1; r < rows; ++r) {
            if (r > 1 && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo.");
            if (!append(out, cap, &used, "{", 1)) return fail(out, cap, "Risultato troppo lungo.");
            for (int c = 0; c < cols; ++c) {
                if (c && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo.");
                if (!append_json_string(out, cap, &used, cells[c]) || !append(out, cap, &used, ":", 1) ||
                    !append_json_string(out, cap, &used, cells[r * 16 + c])) return fail(out, cap, "Risultato troppo lungo.");
            }
            if (!append(out, cap, &used, "}", 1)) return fail(out, cap, "Risultato troppo lungo.");
        }
        if (!append(out, cap, &used, "]", 1)) return fail(out, cap, "Risultato troppo lungo.");
        return 1;
    }
    return 0;
}

static int run_json_data(int op, const char *input, char *out, size_t cap) {
    if (op == 31) {
        char path[512], json[1536];
        if (!parse_pair(input, path, sizeof(path), json, sizeof(json))) return fail(out, cap, "Inserisci percorso e JSON su righe separate.");
        if (!json_valid(json)) return fail(out, cap, "JSON non valido.");
        char keys[16][128], values[16][512]; int count = 0;
        const char *key = path;
        if (strncmp(key, "$.", 2) == 0) key += 2;
        if (strchr(key, '.') || strchr(key, '[') || !json_object_fields(json, keys, values, &count))
            return fail(out, cap, "Questo lettore supporta percorsi di primo livello (es. $.nome).");
        for (int i = 0; i < count; ++i) if (strcmp(key, keys[i]) == 0) return result(out, cap, values[i]);
        return fail(out, cap, "Percorso JSON non trovato.");
    }
    if (op == 32 || op == 94 || op == 95 || op == 96) {
        const char *array_input = input;
        int chunk_size = 0;
        char copy[2048];
        if (op == 96) {
            const char *newline = strchr(input, '\n');
            if (!newline || (size_t)(newline - input) >= sizeof(copy)) return fail(out, cap, "Inserisci la dimensione e l'array su righe separate.");
            memcpy(copy, input, (size_t)(newline - input)); copy[newline - input] = '\0';
            double size; if (!parse_double(copy, &size) || floor(size) != size || size < 1 || size > 10000) return fail(out, cap, "Dimensione gruppi non valida.");
            chunk_size = (int)size; array_input = newline + 1;
        }
        char items[128][512]; int count = 0;
        if (!json_array_items(array_input, items, &count)) return fail(out, cap, "Inserisci un array JSON valido (massimo 128 elementi).");
        if (op == 32 || op == 94) {
            size_t used = 0; out[0] = '\0';
            if (!append(out, cap, &used, "[", 1)) return fail(out, cap, "Risultato troppo lungo.");
            int first = 1;
            for (int i = 0; i < count; ++i) {
                int duplicate = 0; for (int j = 0; j < i; ++j) if (strcmp(items[i], items[j]) == 0) duplicate = 1;
                if (duplicate) continue;
                if (!first && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo.");
                if (!append(out, cap, &used, items[i], strlen(items[i]))) return fail(out, cap, "Risultato troppo lungo.");
                first = 0;
            }
            return append(out, cap, &used, "]", 1) ? 1 : fail(out, cap, "Risultato troppo lungo.");
        }
        if (op == 95) {
            int numeric = 1;
            for (int i = 0; i < count; ++i) { char *end; strtod(items[i], &end); if (end == items[i] || *end) numeric = 0; }
            for (int i = 0; i < count; ++i) for (int j = i + 1; j < count; ++j) {
                int compare;
                if (numeric) compare = strtod(items[i], NULL) > strtod(items[j], NULL);
                else compare = strcmp(items[i], items[j]) > 0;
                if (compare) { char swap[512]; memcpy(swap, items[i], sizeof(swap)); memcpy(items[i], items[j], sizeof(swap)); memcpy(items[j], swap, sizeof(swap)); }
            }
            size_t used = 0; out[0] = '\0';
            if (!append(out, cap, &used, "[", 1)) return fail(out, cap, "Risultato troppo lungo.");
            for (int i = 0; i < count; ++i) { if (i && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo."); if (!append(out, cap, &used, items[i], strlen(items[i]))) return fail(out, cap, "Risultato troppo lungo."); }
            return append(out, cap, &used, "]", 1) ? 1 : fail(out, cap, "Risultato troppo lungo.");
        }
        size_t used = 0; out[0] = '\0';
        if (!append(out, cap, &used, "[", 1)) return fail(out, cap, "Risultato troppo lungo.");
        for (int i = 0; i < count; i += chunk_size) {
            if (i && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo.");
            if (!append(out, cap, &used, "[", 1)) return fail(out, cap, "Risultato troppo lungo.");
            for (int j = i; j < count && j < i + chunk_size; ++j) { if (j > i && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo."); if (!append(out, cap, &used, items[j], strlen(items[j]))) return fail(out, cap, "Risultato troppo lungo."); }
            if (!append(out, cap, &used, "]", 1)) return fail(out, cap, "Risultato troppo lungo.");
        }
        return append(out, cap, &used, "]", 1) ? 1 : fail(out, cap, "Risultato troppo lungo.");
    }
    if (op == 93 || op == 97 || op == 98 || op == 99 || op == 33) {
        const char *json = input;
        if (op == 97) {
                char lines[16][512]; int line_count = split_lines(input, lines, 16); size_t used = 0; out[0] = '\0';
                if (!append(out, cap, &used, "{", 1)) return fail(out, cap, "Risultato troppo lungo.");
                int written = 0;
                for (int i = 0; i < line_count; ++i) {
                    char *equals = strchr(lines[i], '=');
                    if (!equals) return fail(out, cap, "Usa chiave=valore per ogni riga.");
                    *equals = '\0'; trim(lines[i]); trim(equals + 1);
                    if (!lines[i][0]) return fail(out, cap, "Le chiavi non possono essere vuote.");
                    for (int j = 0; j < i; ++j) { char previous[512]; snprintf(previous, sizeof(previous), "%s", lines[j]); char *at = strchr(previous, '='); if (at) *at = '\0'; trim(previous); if (strcmp(previous, lines[i]) == 0) return fail(out, cap, "Chiave duplicata."); }
                    if (written++ && !append(out, cap, &used, ",", 1)) return fail(out, cap, "Risultato troppo lungo.");
                    if (!append_json_string(out, cap, &used, lines[i]) || !append(out, cap, &used, ":", 1) || !append_json_string(out, cap, &used, equals + 1)) return fail(out, cap, "Risultato troppo lungo.");
                }
                return append(out, cap, &used, "}", 1) ? 1 : fail(out, cap, "Risultato troppo lungo.");
        }
        if (op == 33 || op == 93 || op == 98) {
            char keys[16][128], values[16][512]; int count = 0;
            if (!json_valid(json) || !json_object_fields(json, keys, values, &count)) return fail(out, cap, "Inserisci un oggetto JSON semplice.");
            if (op == 98) { size_t used = 0; out[0] = '\0'; for(int i=0;i<count;i++){if(i&&!append(out,cap,&used,"\n",1))return fail(out,cap,"Risultato troppo lungo.");if(!append(out,cap,&used,keys[i],strlen(keys[i])))return fail(out,cap,"Risultato troppo lungo.");}return 1; }
            if (op == 93) {
                size_t used = 0; out[0] = '\0'; if(!append(out,cap,&used,"{",1))return fail(out,cap,"Risultato troppo lungo.");
                for(int i=0;i<count;i++){if(i&&!append(out,cap,&used,",",1))return fail(out,cap,"Risultato troppo lungo.");if(!append_json_string(out,cap,&used,keys[i])||!append(out,cap,&used,":",1)||!append(out,cap,&used,values[i],strlen(values[i])))return fail(out,cap,"Risultato troppo lungo.");}
                return append(out,cap,&used,"}",1)?1:fail(out,cap,"Risultato troppo lungo.");
            }
            for(int i=0;i<count;i++)for(int j=i+1;j<count;j++)if(strcmp(keys[i],keys[j])>0){char k[128],v[512];memcpy(k,keys[i],sizeof(k));memcpy(v,values[i],sizeof(v));memcpy(keys[i],keys[j],sizeof(k));memcpy(values[i],values[j],sizeof(v));memcpy(keys[j],k,sizeof(k));memcpy(values[j],v,sizeof(v));}
            size_t used=0;out[0]='\0';if(!append(out,cap,&used,"{",1))return fail(out,cap,"Risultato troppo lungo.");
            for(int i=0;i<count;i++){if(i&&!append(out,cap,&used,",",1))return fail(out,cap,"Risultato troppo lungo.");if(!append_json_string(out,cap,&used,keys[i])||!append(out,cap,&used,":",1)||!append(out,cap,&used,values[i],strlen(values[i])))return fail(out,cap,"Risultato troppo lungo.");}
            return append(out,cap,&used,"}",1)?1:fail(out,cap,"Risultato troppo lungo.");
        }
        if (!json_valid(json)) return fail(out, cap, "JSON non valido.");
        if (op == 99) {
            while (isspace((unsigned char)*json)) json++;
            if (*json == '{') return result(out, cap, "Tipo: object");
            if (*json == '[') return result(out, cap, "Tipo: array");
            if (*json == '"') return result(out, cap, "Tipo: string");
            if (strncmp(json, "true", 4) == 0 || strncmp(json, "false", 5) == 0) return result(out, cap, "Tipo: boolean");
            if (strncmp(json, "null", 4) == 0) return result(out, cap, "Tipo: null");
            return result(out, cap, "Tipo: number");
        }
    }
    return 0;
}

static int parse_color(const char *input, int rgb[3]) {
    while (isspace((unsigned char)*input)) input++;
    if (*input == '#') input++;
    if (strlen(input) == 3 || strlen(input) == 6) {
        int short_form = strlen(input) == 3;
        for (int i = 0; i < 3; ++i) {
            if (short_form) {
                if (!isxdigit((unsigned char)input[i])) return 0;
                char digits[3] = {input[i], input[i], '\0'};
                rgb[i] = (int)strtol(digits, NULL, 16);
            } else {
                char digits[3] = {input[i * 2], input[i * 2 + 1], '\0'};
                if (!isxdigit((unsigned char)digits[0]) || !isxdigit((unsigned char)digits[1])) return 0;
                rgb[i] = (int)strtol(digits, NULL, 16);
            }
        }
        return 1;
    }
    double values[3];
    int count = parse_numbers(input, values, 4);
    if (count != 3) return 0;
    for (int i = 0; i < 3; ++i) {
        if (values[i] < 0 || values[i] > 255) return 0;
        rgb[i] = (int)lround(values[i]);
    }
    return 1;
}

static void rgb_hex(const int rgb[3], char out[8]) {
    snprintf(out, 8, "#%02X%02X%02X", rgb[0], rgb[1], rgb[2]);
}

static void rgb_hsl(const int rgb[3], double hsl[3]) {
    double r = rgb[0] / 255.0, g = rgb[1] / 255.0, b = rgb[2] / 255.0;
    double max = fmax(r, fmax(g, b)), min = fmin(r, fmin(g, b));
    double d = max - min, h = 0, s = 0, l = (max + min) / 2;
    if (d > 0) {
        s = l > .5 ? d / (2 - max - min) : d / (max + min);
        if (max == r) h = (g - b) / d + (g < b ? 6 : 0);
        else if (max == g) h = (b - r) / d + 2;
        else h = (r - g) / d + 4;
        h *= 60;
    }
    hsl[0] = h; hsl[1] = s * 100; hsl[2] = l * 100;
}

static void hsl_rgb(double h, double s, double l, int rgb[3]) {
    h = fmod(h, 360); if (h < 0) h += 360;
    s /= 100; l /= 100;
    double c = (1 - fabs(2 * l - 1)) * s, x = c * (1 - fabs(fmod(h / 60, 2) - 1)), m = l - c / 2;
    double r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; } else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; } else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; } else { r = c; b = x; }
    rgb[0] = (int)lround((r + m) * 255); rgb[1] = (int)lround((g + m) * 255); rgb[2] = (int)lround((b + m) * 255);
}

static int run_text(int op, const char *input, char *out, size_t cap) {
    size_t n = strlen(input), used = 0;
    char lines[256][512];
    int count = 0;
    out[0] = '\0';
    if (op == 0 || op == 1) {
        for (size_t i = 0; i < n; ++i) {
            char c = input[i];
            if ((op == 0 && c >= 'a' && c <= 'z') || (op == 1 && c >= 'A' && c <= 'Z')) c = (char)(c + (op == 0 ? 'A' - 'a' : 'a' - 'A'));
            if (!append(out, cap, &used, &c, 1)) return fail(out, cap, "Testo troppo lungo.");
        }
        return 1;
    }
    if (op == 2) {
        int start = 1;
        for (size_t i = 0; i < n; ++i) {
            unsigned char c = (unsigned char)input[i];
            if (isalpha(c)) { char v = (char)(start ? toupper(c) : tolower(c)); if (!append(out, cap, &used, &v, 1)) return fail(out, cap, "Testo troppo lungo."); start = 0; }
            else { if (!append(out, cap, &used, (const char *)&input[i], 1)) return fail(out, cap, "Testo troppo lungo."); start = isspace(c) || strchr("([{", c) != NULL; }
        }
        return 1;
    }
    if (op == 3) {
        for (size_t i = n; i > 0; --i) if (!append(out, cap, &used, input + i - 1, 1)) return fail(out, cap, "Testo troppo lungo.");
        return 1;
    }
    count = split_lines(input, lines, 256);
    if (op == 4 || op == 7 || op == 8 || op == 9) {
        if (op == 7) {
            for (int i = 0; i < count; ++i) for (int j = i + 1; j < count; ++j)
                if (strcmp(lines[i], lines[j]) > 0) { char t[512]; memcpy(t, lines[i], sizeof(t)); memcpy(lines[i], lines[j], sizeof(t)); memcpy(lines[j], t, sizeof(t)); }
        }
        for (int i = 0; i < count; ++i) {
            trim(lines[i]);
            if (op == 4 && !lines[i][0]) continue;
            if (op == 8) { int duplicate = 0; for (int j = 0; j < i; ++j) if (strcmp(lines[i], lines[j]) == 0) duplicate = 1; if (duplicate) continue; }
            char numbered[560];
            const char *line = lines[i];
            if (op == 9) { snprintf(numbered, sizeof(numbered), "%d. %s", i + 1, line); line = numbered; }
            if (used && !append(out, cap, &used, "\n", 1)) return fail(out, cap, "Risultato troppo lungo.");
            if (!append(out, cap, &used, line, strlen(line))) return fail(out, cap, "Risultato troppo lungo.");
        }
        return 1;
    }
    if (op == 5) {
        int pending_space = 0;
        for (size_t i = 0; i < n; ++i) {
            if (isspace((unsigned char)input[i])) pending_space = used > 0;
            else {
                if (pending_space && !append(out, cap, &used, " ", 1)) return fail(out, cap, "Testo troppo lungo.");
                if (!append(out, cap, &used, input + i, 1)) return fail(out, cap, "Testo troppo lungo.");
                pending_space = 0;
            }
        }
        return 1;
    }
    if (op == 6) {
        for (int i = 0; i < count; ++i) {
            trim(lines[i]); if (!lines[i][0]) continue;
            if (used && !append(out, cap, &used, "\n", 1)) return fail(out, cap, "Risultato troppo lungo.");
            if (!append(out, cap, &used, lines[i], strlen(lines[i]))) return fail(out, cap, "Risultato troppo lungo.");
        }
        return 1;
    }
    return 0;
}

static int run_writing(int op, const char *input, char *out, size_t cap) {
    size_t bytes = strlen(input), chars = 0, no_space = 0, words = 0, used = 0;
    int in_word = 0, sentences = 0;
    out[0] = '\0';
    for (size_t i = 0; i < bytes; ++i) {
        unsigned char c = (unsigned char)input[i];
        if ((c & 0xC0) != 0x80) { chars++; if (!isspace(c)) no_space++; }
        if (isspace(c)) in_word = 0;
        else if (!in_word) { words++; in_word = 1; }
        if (c == '.' || c == '!' || c == '?') sentences++;
    }
    if (op == 10) return resultf(out, cap, "Caratteri: %zu\nSenza spazi: %zu\nByte UTF-8: %zu", chars, no_space, bytes);
    if (op == 11) return resultf(out, cap, "Parole: %zu", words);
    if (op == 12) return resultf(out, cap, "Frasi: %d", sentences);
    if (op == 13) {
        size_t seconds = (words * 60 + 199) / 200;
        if (seconds == 0) seconds = 1;
        return resultf(out, cap, "%zu parole - circa %zu min %zu s", words, seconds / 60, seconds % 60);
    }
    if (op == 14) {
        int sentence_start = 1;
        for (size_t i = 0; i < bytes; ++i) {
            unsigned char c = (unsigned char)input[i];
            char value = (char)(sentence_start ? toupper(c) : tolower(c));
            if (!append(out, cap, &used, &value, 1)) return fail(out, cap, "Testo troppo lungo.");
            sentence_start = (c == '.' || c == '!' || c == '?');
            if (isspace(c) && sentence_start) continue;
        }
        return 1;
    }
    if (op == 15) {
        int upper = 1;
        for (size_t i = 0; i < bytes; ++i) {
            unsigned char c = (unsigned char)input[i];
            if (isalpha(c)) { char value = (char)(upper ? toupper(c) : tolower(c)); if (!append(out, cap, &used, &value, 1)) return fail(out, cap, "Testo troppo lungo."); upper = !upper; }
            else if (!append(out, cap, &used, input + i, 1)) return fail(out, cap, "Testo troppo lungo.");
        }
        return 1;
    }
    if (op == 16) {
        static const struct { const char *from; const char *to; } accents[] = {
            {"à","a"},{"á","a"},{"â","a"},{"ä","a"},{"è","e"},{"é","e"},{"ê","e"},{"ë","e"},
            {"ì","i"},{"í","i"},{"î","i"},{"ï","i"},{"ò","o"},{"ó","o"},{"ô","o"},{"ö","o"},
            {"ù","u"},{"ú","u"},{"û","u"},{"ü","u"},{"À","A"},{"Á","A"},{"È","E"},{"É","E"},
            {"Ì","I"},{"Í","I"},{"Ò","O"},{"Ó","O"},{"Ù","U"},{"Ú","U"}
        };
        for (size_t i = 0; i < bytes;) {
            int replaced = 0;
            for (size_t j = 0; j < sizeof(accents) / sizeof(accents[0]); ++j) {
                size_t n = strlen(accents[j].from);
                if (strncmp(input + i, accents[j].from, n) == 0) {
                    if (!append(out, cap, &used, accents[j].to, 1)) return fail(out, cap, "Testo troppo lungo.");
                    i += n; replaced = 1; break;
                }
            }
            if (!replaced) { if (!append(out, cap, &used, input + i, 1)) return fail(out, cap, "Testo troppo lungo."); i++; }
        }
        return 1;
    }
    if (op >= 17 && op <= 19) {
        int first = 1, capitalize = 0;
        for (size_t i = 0; i < bytes; ++i) {
            unsigned char c = (unsigned char)input[i];
            if (isalnum(c)) {
                char value = (char)((op == 17 && capitalize) ? toupper(c) : tolower(c));
                if (!append(out, cap, &used, &value, 1)) return fail(out, cap, "Testo troppo lungo.");
                first = 0; capitalize = 0;
            } else if (!first) {
                if (op == 18 && !append(out, cap, &used, "_", 1)) return fail(out, cap, "Testo troppo lungo.");
                if (op == 19 && !append(out, cap, &used, "-", 1)) return fail(out, cap, "Testo troppo lungo.");
                if (op == 17) capitalize = 1;
                first = 1;
            }
        }
        return 1;
    }
    return 0;
}

static int parse_iso_date(const char *input, struct tm *value) {
    int year, month, day, hour = 0, minute = 0, second = 0;
    if (sscanf(input, "%4d-%2d-%2dT%2d:%2d:%2d", &year, &month, &day, &hour, &minute, &second) < 3 &&
        sscanf(input, "%4d-%2d-%2d %2d:%2d:%2d", &year, &month, &day, &hour, &minute, &second) < 3) return 0;
    if (year < 1 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60) return 0;
    memset(value, 0, sizeof(*value));
    value->tm_year = year - 1900; value->tm_mon = month - 1; value->tm_mday = day;
    value->tm_hour = hour; value->tm_min = minute; value->tm_sec = second;
    time_t stamp = timegm(value);
    struct tm check;
    if (!gmtime_r(&stamp, &check) || check.tm_year != year - 1900 || check.tm_mon != month - 1 || check.tm_mday != day) return 0;
    *value = check;
    return 1;
}

static int run_dates(int op, const char *input, char *out, size_t cap) {
    char first[256], second[256];
    struct tm a, b;
    if (op == 50) {
        double stamp;
        if (!parse_double(input, &stamp)) return fail(out, cap, "Timestamp non valido.");
        if (fabs(stamp) < 1e12) stamp *= 1000;
        if (fabs(stamp) > 8640000000000000.0) return fail(out, cap, "Timestamp fuori intervallo.");
        time_t seconds = (time_t)floor(stamp / 1000);
        if (!gmtime_r(&seconds, &a)) return fail(out, cap, "Timestamp fuori intervallo.");
        char formatted[40]; strftime(formatted, sizeof(formatted), "%Y-%m-%dT%H:%M:%SZ", &a);
        return resultf(out, cap, "%s\nUnix (s): %lld", formatted, (long long)seconds);
    }
    if (op == 51) {
        if (!parse_iso_date(input, &a)) return fail(out, cap, "Data non valida: usa AAAA-MM-GG o ISO 8601.");
        time_t seconds = timegm(&a);
        return resultf(out, cap, "Secondi: %lld\nMillisecondi: %lld", (long long)seconds, (long long)seconds * 1000);
    }
    if (op == 58) {
        if (!parse_iso_date(input, &a)) return fail(out, cap, "Data non valida.");
        time_t deadline = timegm(&a), now = time(NULL);
        long long remain = (long long)(deadline - now);
        if (remain <= 0) return result(out, cap, "La data e trascorsa.");
        return resultf(out, cap, "%lld giorni, %lld ore, %lld minuti", remain / 86400, remain / 3600 % 24, remain / 60 % 60);
    }
    if (op == 52 || op == 53 || op == 54 || op == 56) {
        if (!parse_pair(input, first, sizeof(first), second, sizeof(second))) return fail(out, cap, "Inserisci i due valori su righe separate.");
        if (!parse_iso_date(first, &a)) return fail(out, cap, "Data non valida: usa AAAA-MM-GG.");
        if (op == 52 || op == 56) {
            if (!parse_iso_date(second, &b)) return fail(out, cap, "Seconda data non valida.");
            time_t start = timegm(&a), end = timegm(&b);
            long long days = llabs((long long)(end - start)) / 86400;
            if (op == 52) return resultf(out, cap, "Differenza: %lld giorni", days);
            if (end < start) return fail(out, cap, "La data finale deve essere successiva o uguale.");
            int weekdays = 0;
            for (time_t day = start + 86400; day <= end; day += 86400) { struct tm current; gmtime_r(&day, &current); if (current.tm_wday != 0 && current.tm_wday != 6) weekdays++; }
            return resultf(out, cap, "Giorni lavorativi (lun-ven): %d", weekdays);
        }
        double amount;
        if (!parse_double(second, &amount) || floor(amount) != amount) return fail(out, cap, "Inserisci una quantita intera.");
        if (op == 53 && (amount < -1000000 || amount > 1000000)) return fail(out, cap, "I giorni devono essere compresi tra -1.000.000 e 1.000.000.");
        if (op == 54 && (amount < -120000 || amount > 120000)) return fail(out, cap, "I mesi devono essere compresi tra -120.000 e 120.000.");
        if (op == 53) a.tm_mday += (int)amount;
        else if (op == 54) {
            int day = a.tm_mday;
            a.tm_mday = 1;
            a.tm_mon += (int)amount;
            time_t target_month = timegm(&a);
            if (!gmtime_r(&target_month, &a)) return fail(out, cap, "Data risultante fuori intervallo.");
            struct tm next_month = a;
            next_month.tm_mon++;
            next_month.tm_mday = 0;
            time_t last_day = timegm(&next_month);
            if (!gmtime_r(&last_day, &next_month)) return fail(out, cap, "Data risultante fuori intervallo.");
            a.tm_mday = day < next_month.tm_mday ? day : next_month.tm_mday;
        }
        time_t stamp = timegm(&a);
        if (!gmtime_r(&stamp, &a)) return fail(out, cap, "Data risultante fuori intervallo.");
        char formatted[16]; strftime(formatted, sizeof(formatted), "%Y-%m-%d", &a);
        return result(out, cap, formatted);
    }
    if (op == 55) {
        if (!parse_iso_date(input, &a)) return fail(out, cap, "Data di nascita non valida.");
        time_t now = time(NULL); gmtime_r(&now, &b);
        int years = b.tm_year - a.tm_year, months = b.tm_mon - a.tm_mon;
        if (b.tm_mday < a.tm_mday) months--;
        if (months < 0) { years--; months += 12; }
        if (years < 0) return fail(out, cap, "La data di nascita non puo essere nel futuro.");
        return resultf(out, cap, "%d anni e %d mesi", years, months);
    }
    if (op == 57) {
        if (!parse_iso_date(input, &a)) return fail(out, cap, "Data non valida.");
        int weekday = a.tm_wday == 0 ? 7 : a.tm_wday;
        a.tm_mday += 4 - weekday;
        time_t thursday = timegm(&a); gmtime_r(&thursday, &a);
        int iso_year = a.tm_year + 1900;
        struct tm jan4 = {0}; jan4.tm_year = iso_year - 1900; jan4.tm_mon = 0; jan4.tm_mday = 4;
        time_t start = timegm(&jan4); gmtime_r(&start, &jan4);
        int jan4day = jan4.tm_wday == 0 ? 7 : jan4.tm_wday;
        jan4.tm_mday -= jan4day - 1; start = timegm(&jan4);
        int week = (int)((thursday - start) / (7 * 86400)) + 1;
        return resultf(out, cap, "Settimana ISO: %02d\nAnno ISO: %d", week, iso_year);
    }
    if (op == 59) {
        double value;
        if (!parse_double(input, &value) || value < 0 || floor(value) != value || value > 9007199254740991.0) return fail(out, cap, "Inserisci secondi interi non negativi.");
        long long s = (long long)value;
        return resultf(out, cap, "%lldg %02lld:%02lld:%02lld", s / 86400, s / 3600 % 24, s / 60 % 60, s % 60);
    }
    return 0;
}

typedef struct { const char *cursor; int invalid; } MathParser;

static double math_expression(MathParser *parser);
static double math_unary(MathParser *parser);

static void math_spaces(MathParser *parser) {
    while (isspace((unsigned char)*parser->cursor)) parser->cursor++;
}

static double math_primary(MathParser *parser) {
    math_spaces(parser);
    if (*parser->cursor == '(') {
        parser->cursor++;
        double value = math_expression(parser);
        math_spaces(parser);
        if (*parser->cursor != ')') parser->invalid = 1;
        else parser->cursor++;
        return value;
    }
    char *end;
    errno = 0;
    double value = strtod(parser->cursor, &end);
    if (end == parser->cursor || errno == ERANGE || !isfinite(value)) { parser->invalid = 1; return 0; }
    parser->cursor = end;
    return value;
}

static double math_power(MathParser *parser) {
    double base = math_primary(parser);
    math_spaces(parser);
    if (*parser->cursor == '^') {
        parser->cursor++;
        double exponent = math_unary(parser);
        base = pow(base, exponent);
        if (!isfinite(base)) parser->invalid = 1;
    }
    return base;
}

static double math_unary(MathParser *parser) {
    math_spaces(parser);
    if (*parser->cursor == '+') { parser->cursor++; return math_unary(parser); }
    if (*parser->cursor == '-') { parser->cursor++; return -math_unary(parser); }
    return math_power(parser);
}

static double math_term(MathParser *parser) {
    double value = math_unary(parser);
    for (;;) {
        math_spaces(parser);
        char op = *parser->cursor;
        if (op != '*' && op != '/' && op != '%') return value;
        parser->cursor++;
        double right = math_unary(parser);
        if ((op == '/' || op == '%') && right == 0) { parser->invalid = 1; return 0; }
        value = op == '*' ? value * right : op == '/' ? value / right : fmod(value, right);
    }
}

static double math_expression(MathParser *parser) {
    double value = math_term(parser);
    for (;;) {
        math_spaces(parser);
        char op = *parser->cursor;
        if (op != '+' && op != '-') return value;
        parser->cursor++;
        double right = math_term(parser);
        value = op == '+' ? value + right : value - right;
    }
}

static int run_math(int op, const char *input, char *out, size_t cap) {
    double nums[128];
    int n = parse_numbers(input, nums, 128);
    if (op == 40) {
        MathParser parser = {input, 0};
        double value = math_expression(&parser);
        math_spaces(&parser);
        if (parser.invalid || *parser.cursor || !isfinite(value)) return fail(out, cap, "Espressione non valida o divisione per zero.");
        return resultf(out, cap, "%.12g", value);
    }
    if (op == 41 || op == 42 || op == 48) {
        char a[256], b[256]; double x, y;
        if (!parse_pair(input, a, sizeof(a), b, sizeof(b)) || !parse_double(a, &x) || !parse_double(b, &y)) return fail(out, cap, "Inserisci due numeri validi, uno per riga.");
        if (op == 41) return resultf(out, cap, "%.12g%% di %.12g = %.12g", y, x, x * y / 100);
        if (op == 42) { if (x == 0) return fail(out, cap, "Il valore iniziale non puo essere zero."); return resultf(out, cap, "%.2f%%", (y - x) / fabs(x) * 100); }
        if (floor(x) != x || floor(y) != y || fabs(x) > 9007199254740991.0 || fabs(y) > 9007199254740991.0) return fail(out, cap, "Inserisci due interi sicuri.");
        long long a1 = (long long)x, b1 = (long long)y, aa = llabs(a1), bb = llabs(b1);
        while (bb) { long long t = aa % bb; aa = bb; bb = t; }
        if (!aa) return resultf(out, cap, "MCD: 0\nmcm: 0");
        return resultf(out, cap, "MCD: %lld\nmcm: %lld", aa, llabs(a1 / aa * b1));
    }
    if (n <= 0) return fail(out, cap, "Inserisci uno o piu numeri validi.");
    if (op == 43 || op == 44 || op == 45 || op == 46) {
        double value = 0;
        if (op == 43) { for (int i = 0; i < n; ++i) value += nums[i] / n; return resultf(out, cap, "Media: %.12g", value); }
        if (op == 44) {
            for (int i = 0; i < n; ++i) for (int j = i + 1; j < n; ++j) if (nums[i] > nums[j]) { double t = nums[i]; nums[i] = nums[j]; nums[j] = t; }
            value = n % 2 ? nums[n / 2] : nums[n / 2 - 1] / 2 + nums[n / 2] / 2;
            return resultf(out, cap, "Mediana: %.12g", value);
        }
        if (op == 45) {
            for (int i = 0; i < n; ++i) value += nums[i] / n;
            double variance = 0; for (int i = 0; i < n; ++i) variance += (nums[i] - value) * (nums[i] - value) / n;
            return resultf(out, cap, "Deviazione standard (popolazione): %.12g", sqrt(variance));
        }
        double min = nums[0], max = nums[0]; for (int i = 1; i < n; ++i) { if (nums[i] < min) min = nums[i]; if (nums[i] > max) max = nums[i]; }
        return resultf(out, cap, "Minimo: %.12g\nMassimo: %.12g\nIntervallo: %.12g", min, max, max - min);
    }
    if (op == 47) {
        double x; if (!parse_double(input, &x) || floor(x) != x || x < 0 || x > 1000000000) return fail(out, cap, "Inserisci un intero tra 0 e 1.000.000.000.");
        long long v = (long long)x; if (v < 2) return resultf(out, cap, "%.0f non e primo.", x);
        for (long long i = 2; i <= v / i; ++i) if (v % i == 0) return resultf(out, cap, "%.0f non e primo (divisibile per %lld).", x, i);
        return resultf(out, cap, "%.0f e primo.", x);
    }
    if (op == 49) {
        double x; if (!parse_double(input, &x) || floor(x) != x || fabs(x) > 9007199254740991.0) return fail(out, cap, "Inserisci un intero sicuro.");
        long long v = (long long)x; char binary[80], octal[32], hex[32];
        unsigned long long value = (unsigned long long)v;
        char reversed[80]; size_t digits=0;
        do { reversed[digits++]=(char)('0'+(value&1)); value>>=1; } while(value&&digits<sizeof(reversed));
        for(size_t i=0;i<digits;i++)binary[i]=reversed[digits-i-1];
        binary[digits]='\0';
        snprintf(octal, sizeof(octal), "%llo", (unsigned long long)v);
        snprintf(hex, sizeof(hex), "%llX", (unsigned long long)v);
        return resultf(out, cap, "Binario: %s\nOttale: %s\nEsadecimale: %s", binary, octal, hex);
    }
    return 0;
}

static int run_colors(int op, const char *input, char *out, size_t cap) {
    int rgb[3]; double hsl[3];
    char first[128], second[128];
    if (op == 63 || op == 66 || op == 67 || op == 69) {
        if (!parse_pair(input, first, sizeof(first), second, sizeof(second))) return fail(out, cap, "Inserisci i due valori su righe separate.");
    } else snprintf(first, sizeof(first), "%s", input);
    if (op == 63) {
        double vals[3]; int cnt = parse_numbers(input, vals, 4);
        if (cnt != 3 || vals[1] < 0 || vals[1] > 100 || vals[2] < 0 || vals[2] > 100) return fail(out, cap, "Inserisci tonalita, saturazione e luminosita (0-100).");
        hsl_rgb(vals[0], vals[1], vals[2], rgb); char hex[8]; rgb_hex(rgb, hex); return resultf(out, cap, "RGB: %d, %d, %d\nHEX: %s", rgb[0], rgb[1], rgb[2], hex);
    }
    if (!parse_color(first, rgb)) return fail(out, cap, "Colore non valido: usa #RRGGBB oppure R, G, B.");
    if (op == 60) return resultf(out, cap, "RGB: %d, %d, %d\nCSS: rgb(%d, %d, %d)", rgb[0], rgb[1], rgb[2], rgb[0], rgb[1], rgb[2]);
    if (op == 61) { char hex[8]; rgb_hex(rgb, hex); return result(out, cap, hex); }
    rgb_hsl(rgb, hsl);
    if (op == 62) return resultf(out, cap, "HSL: %.0f, %.0f%%, %.0f%%", hsl[0], hsl[1], hsl[2]);
    if (op == 64) { hsl_rgb(hsl[0] + 180, hsl[1], hsl[2], rgb); char hex[8]; rgb_hex(rgb, hex); return result(out, cap, hex); }
    if (op == 65) { rgb[0] = 255-rgb[0]; rgb[1] = 255-rgb[1]; rgb[2] = 255-rgb[2]; char hex[8]; rgb_hex(rgb, hex); return result(out, cap, hex); }
    if (op == 66) {
        int b[3]; if (!parse_color(second, b)) return fail(out, cap, "Secondo colore non valido.");
        char hex[8]; for (int i = 0; i < 3; ++i) rgb[i] = (rgb[i] + b[i] + 1) / 2; rgb_hex(rgb, hex); return result(out, cap, hex);
    }
    if (op == 67) {
        int b[3]; if (!parse_color(second, b)) return fail(out, cap, "Secondo colore non valido.");
        double l1, l2, channels1[3], channels2[3];
        for (int i=0;i<3;i++){double c=rgb[i]/255.0;channels1[i]=c<=.04045?c/12.92:pow((c+.055)/1.055,2.4);c=b[i]/255.0;channels2[i]=c<=.04045?c/12.92:pow((c+.055)/1.055,2.4);}
        l1=.2126*channels1[0]+.7152*channels1[1]+.0722*channels1[2];l2=.2126*channels2[0]+.7152*channels2[1]+.0722*channels2[2];
        double ratio=(fmax(l1,l2)+.05)/(fmin(l1,l2)+.05);
        return resultf(out,cap,"Contrasto: %.2f:1\nWCAG AA testo normale: %s\nWCAG AA testo grande: %s",ratio,ratio>=4.5?"superato":"non superato",ratio>=3?"superato":"non superato");
    }
    if (op == 68 || op == 69) {
        if (op == 69) { double delta; if (!parse_double(second,&delta)||delta < -100||delta>100) return fail(out,cap,"Variazione da -100 a 100."); hsl[2]=fmax(0,fmin(100,hsl[2]+delta)); }
        else {
            size_t used=0; for(int d=-40;d<=40;d+=20){int c[3];char hex[8];hsl_rgb(hsl[0],hsl[1],fmax(0,fmin(100,hsl[2]+d)),c);rgb_hex(c,hex);if(used&&!append(out,cap,&used,"\n",1))return fail(out,cap,"Risultato troppo lungo.");if(!append(out,cap,&used,hex,7))return fail(out,cap,"Risultato troppo lungo.");}return 1;
        }
        hsl_rgb(hsl[0],hsl[1],hsl[2],rgb);char hex[8];rgb_hex(rgb,hex);return result(out,cap,hex);
    }
    return 0;
}

static int secure_random(unsigned char *bytes, size_t count) {
    int fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return 0;
    size_t read_total = 0;
    while (read_total < count) {
        ssize_t got = read(fd, bytes + read_total, count - read_total);
        if (got <= 0) { close(fd); return 0; }
        read_total += (size_t)got;
    }
    close(fd);
    return 1;
}

static int random_bounded(uint32_t range, uint32_t *value) {
    if (range == 0) return 0;
    uint32_t threshold = (uint32_t)(-range) % range;
    do { if (!secure_random((unsigned char *)value, sizeof(*value))) return 0; } while (*value < threshold);
    *value %= range;
    return 1;
}

static int decode_base32(const char *input, unsigned char *bytes, size_t capacity, size_t *length) {
    uint32_t buffer = 0; int bits = 0; size_t used = 0;
    for (const unsigned char *p = (const unsigned char *)input; *p; ++p) {
        if (isspace(*p) || *p == '=') continue;
        unsigned char c = (unsigned char)toupper(*p);
        int value = c >= 'A' && c <= 'Z' ? c - 'A' : c >= '2' && c <= '7' ? c - '2' + 26 : -1;
        if (value < 0) return 0;
        buffer = (buffer << 5) | (unsigned)value;
        bits += 5;
        if (bits >= 8) {
            bits -= 8;
            if (used >= capacity) return 0;
            bytes[used++] = (unsigned char)((buffer >> bits) & 255);
        }
    }
    *length = used;
    return used > 0;
}

static int run_security(int op, const char *input, char *out, size_t cap) {
    if (op >= 80 && op <= 83) {
#ifdef __ANDROID__
        static const char *algorithms[] = {"SHA-1", "SHA-256", "SHA-384", "SHA-512"};
        return java_digest(algorithms[op - 80], input, out, cap) ? 1 : fail(out, cap, "Calcolo hash non disponibile.");
#else
        return fail(out, cap, "Calcolo hash disponibile nella versione Android.");
#endif
    }
    if (op == 84) {
        double parsed; if (!parse_double(input, &parsed) || floor(parsed) != parsed || parsed < 8 || parsed > 128) return fail(out, cap, "La lunghezza deve essere un intero tra 8 e 128.");
        static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*+-=?";
        size_t length = (size_t)parsed;
        for (size_t i = 0; i < length; ++i) { uint32_t choice; if (!random_bounded((uint32_t)(sizeof(alphabet) - 1), &choice)) return fail(out, cap, "Generatore casuale sicuro non disponibile."); out[i] = alphabet[choice]; }
        out[length] = '\0'; return 1;
    }
    if (op == 85) {
        size_t length = strlen(input); int lower=0, upper=0, digit=0, symbol=0;
        for(size_t i=0;i<length;i++){unsigned char c=(unsigned char)input[i];lower|=islower(c);upper|=isupper(c);digit|=isdigit(c);symbol|=!isalnum(c);}
        int pool=lower*26+upper*26+digit*10+symbol*33;
        double entropy=length*log2((double)(pool?pool:1));
        const char *label=entropy<28?"molto debole":entropy<36?"debole":entropy<60?"discreta":entropy<80?"forte":"molto forte";
        return resultf(out,cap,"Stima: %s\nLunghezza: %zu\nEntropia teorica: %.1f bit\nNota: stima indicativa.",label,length,entropy);
    }
    if (op == 86) {
        char first[128], second[128]; double min_d,max_d;
        if(!parse_pair(input,first,sizeof(first),second,sizeof(second))||!parse_double(first,&min_d)||!parse_double(second,&max_d)||floor(min_d)!=min_d||floor(max_d)!=max_d||max_d<min_d||max_d-min_d>4294967294.0)return fail(out,cap,"Inserisci minimo e massimo interi validi.");
        uint32_t offset; if(!random_bounded((uint32_t)(max_d-min_d+1),&offset))return fail(out,cap,"Generatore casuale sicuro non disponibile.");
        return resultf(out,cap,"%.0f",min_d+offset);
    }
    if (op == 87) {
        double n; if(!parse_double(input,&n)||floor(n)!=n||n<1||n>256)return fail(out,cap,"Inserisci un numero di byte tra 1 e 256.");
        unsigned char bytes[256];if(!secure_random(bytes,(size_t)n))return fail(out,cap,"Generatore casuale sicuro non disponibile.");
        size_t used=0;static const char hex[]="0123456789abcdef";for(size_t i=0;i<(size_t)n;i++){char pair[2]={hex[bytes[i]>>4],hex[bytes[i]&15]};if(i&&!append(out,cap,&used," ",1))return fail(out,cap,"Risultato troppo lungo.");if(!append(out,cap,&used,pair,2))return fail(out,cap,"Risultato troppo lungo.");}return 1;
    }
    if (op == 88) {
        double n;if(!parse_double(input,&n)||floor(n)!=n||n<1||n>100)return fail(out,cap,"Inserisci un numero di UUID tra 1 e 100.");
        size_t used=0;static const char hex[]="0123456789abcdef";
        for(int item=0;item<(int)n;item++){unsigned char b[16];if(!secure_random(b,sizeof(b)))return fail(out,cap,"Generatore casuale sicuro non disponibile.");b[6]=(unsigned char)((b[6]&15)|64);b[8]=(unsigned char)((b[8]&63)|128);if(item&&!append(out,cap,&used,"\n",1))return fail(out,cap,"Risultato troppo lungo.");for(int i=0;i<16;i++){if(i==4||i==6||i==8||i==10)if(!append(out,cap,&used,"-",1))return fail(out,cap,"Risultato troppo lungo.");char pair[2]={hex[b[i]>>4],hex[b[i]&15]};if(!append(out,cap,&used,pair,2))return fail(out,cap,"Risultato troppo lungo.");}}
        return 1;
    }
    if (op == 89) {
        unsigned char key[64], message[8]={0};size_t key_len=0;
        if(!decode_base32(input,key,sizeof(key),&key_len))return fail(out,cap,"Segreto Base32 non valido.");
        uint64_t counter=(uint64_t)time(NULL)/30;for(int i=7;i>=0;i--){message[i]=(unsigned char)(counter&255);counter>>=8;}
#ifdef __ANDROID__
        unsigned char mac[20];
        if(!java_hmac_sha1(key,key_len,message,mac))return fail(out,cap,"TOTP non disponibile.");
        int offset=mac[19]&15;uint32_t code=((uint32_t)(mac[offset]&127)<<24)|((uint32_t)mac[offset+1]<<16)|((uint32_t)mac[offset+2]<<8)|mac[offset+3];code%=1000000;
        return resultf(out,cap,"%06u\nValido per circa %lld secondi.",code,30-(long long)time(NULL)%30);
#else
        return fail(out,cap,"TOTP disponibile nella versione Android.");
#endif
    }
    return 0;
}

static int run_codes(int op, const char *input, char *out, size_t cap) {
    size_t used = 0;
    out[0] = '\0';
    if (op == 70 || op == 71) {
        static const char *const morse[] = {".-","-...","-.-.","-..",".","..-.","--.","....","..",".---","-.-",".-..","--","-.","---",".--.","--.-",".-.","...","-","..-","...-",".--","-..-","-.--","--..","-----",".----","..---","...--","....-",".....","-....","--...","---..","----."};
        if (op == 70) {
            for (size_t i=0;i<strlen(input);i++) {
                unsigned char c=(unsigned char)toupper((unsigned char)input[i]);
                if (isspace(c)) { if(used && !append(out,cap,&used," / ",3))return fail(out,cap,"Risultato troppo lungo."); continue; }
                int idx = c>='A'&&c<='Z'?c-'A':c>='0'&&c<='9'?26+c-'0':-1;
                if(idx<0)return fail(out,cap,"Morse supporta solo lettere e numeri.");
                if(used&&!append(out,cap,&used," ",1))return fail(out,cap,"Risultato troppo lungo.");
                if(!append(out,cap,&used,morse[idx],strlen(morse[idx])))return fail(out,cap,"Risultato troppo lungo.");
            }
            return 1;
        }
        char copy[2048]; if(strlen(input)>=sizeof(copy))return fail(out,cap,"Input troppo lungo.");snprintf(copy,sizeof(copy),"%s",input);
        char *save=NULL; for(char *token=strtok_r(copy," ",&save);token;token=strtok_r(NULL," ",&save)){
            int found=-1;for(int j=0;j<36;j++)if(strcmp(token,morse[j])==0){found=j;break;}
            if(found>=0){char c=(char)(found<26?'A'+found:'0'+found-26);if(!append(out,cap,&used,&c,1))return fail(out,cap,"Risultato troppo lungo.");}
            else if(strcmp(token,"/")==0){if(!append(out,cap,&used," ",1))return fail(out,cap,"Risultato troppo lungo.");}
            else return fail(out,cap,"Sequenza Morse non riconosciuta.");
        }return 1;
    }
    if (op == 72 || op == 73) {
        if (op == 72) { for(size_t i=0;input[i];i++){unsigned char c=(unsigned char)input[i];for(int bit=7;bit>=0;bit--){char b=((c>>bit)&1)?'1':'0';if(!append(out,cap,&used,&b,1))return fail(out,cap,"Risultato troppo lungo.");}if(input[i+1]&&!append(out,cap,&used," ",1))return fail(out,cap,"Risultato troppo lungo.");}return 1;}
        char copy[2048];if(strlen(input)>=sizeof(copy))return fail(out,cap,"Input troppo lungo.");snprintf(copy,sizeof(copy),"%s",input);char *save=NULL;
        for(char *t=strtok_r(copy," ",&save);t;t=strtok_r(NULL," ",&save)){if(strlen(t)!=8)return fail(out,cap,"Ogni byte binario deve avere 8 bit.");int v=0;for(int j=0;j<8;j++){if(t[j]!='0'&&t[j]!='1')return fail(out,cap,"Usa solo 0 e 1.");v=v*2+t[j]-'0';}char c=(char)v;if(!append(out,cap,&used,&c,1))return fail(out,cap,"Risultato troppo lungo.");}return 1;
    }
    if (op == 74 || op == 75) {
        if (op == 74) { static const char h[]="0123456789ABCDEF";for(size_t i=0;input[i];i++){unsigned char c=(unsigned char)input[i];char pair[2]={h[c>>4],h[c&15]};if(used&&!append(out,cap,&used," ",1))return fail(out,cap,"Risultato troppo lungo.");if(!append(out,cap,&used,pair,2))return fail(out,cap,"Risultato troppo lungo.");}return 1;}
        char copy[2048];if(strlen(input)>=sizeof(copy))return fail(out,cap,"Input troppo lungo.");snprintf(copy,sizeof(copy),"%s",input);char *save=NULL;for(char*t=strtok_r(copy," ,\t\n",&save);t;t=strtok_r(NULL," ,\t\n",&save)){if(strlen(t)!=2||!isxdigit((unsigned char)t[0])||!isxdigit((unsigned char)t[1]))return fail(out,cap,"Inserisci byte esadecimali di due cifre.");char c=(char)strtol(t,NULL,16);if(!append(out,cap,&used,&c,1))return fail(out,cap,"Risultato troppo lungo.");}return 1;
    }
    if (op == 76) {
        for (size_t i=0; input[i]; ++i) { unsigned char c=(unsigned char)input[i]; if(c<128){if(!resultf(out,cap,"U+%04X  %c",c,isprint(c)?c:' '))return 0;}else{if(!resultf(out,cap,"Carattere UTF-8 byte 0x%02X",c))return 0;}return 1; }
        return 1;
    }
    if (op == 77 || op == 78) {
        char amount[128], text[2048]; int shift=13;
        if(op==78){if(!parse_pair(input,amount,sizeof(amount),text,sizeof(text)))return fail(out,cap,"Inserisci lo spostamento e il testo su due righe.");double v;if(!parse_double(amount,&v)||floor(v)!=v||v < -25||v>25)return fail(out,cap,"Lo spostamento deve essere un intero tra -25 e 25.");shift=(int)v;}
        else snprintf(text,sizeof(text),"%s",input);
        for(size_t i=0;text[i];i++){char c=text[i];if(c>='a'&&c<='z')c=(char)('a'+(c-'a'+shift+26)%26);else if(c>='A'&&c<='Z')c=(char)('A'+(c-'A'+shift+26)%26);if(!append(out,cap,&used,&c,1))return fail(out,cap,"Risultato troppo lungo.");}return 1;
    }
    if (op == 79) {
        const char *scheme=strstr(input,"://"); if(!scheme)return fail(out,cap,"URL non valida: manca il protocollo.");
        const char *host=scheme+3,*end=strpbrk(host,"/?#");size_t hn=end?(size_t)(end-host):strlen(host);
        const char *path=end&&*end=='/'?end:"/";
        return resultf(out,cap,"Protocollo: %.*s\nDominio: %.*s\nPercorso: %s",(int)(scheme-input),input,(int)hn,host,path);
    }
    return 0;
}

int ct_category_count(void) { return (int)(sizeof(categories) / sizeof(categories[0])); }
const char *ct_category_name(int category) { return category >= 0 && category < ct_category_count() ? categories[category] : NULL; }
int ct_family_count(int category) { int n=0;for(size_t i=0;i<sizeof(families)/sizeof(families[0]);i++)if(families[i].category==category)n++;return n; }
const CtFamily *ct_family_at(int category, int index) {
    static CtFamily item; int n=0;
    for(size_t i=0;i<sizeof(families)/sizeof(families[0]);i++)if(families[i].category==category){if(n++==index){item.category=category;item.name=families[i].name;return &item;}}
    return NULL;
}
int ct_tool_count(int category, int family) {
    int n=0;for(size_t i=0;i<sizeof(families)/sizeof(families[0]);i++)if(families[i].category==category){if(n++==family)return families[i].tool_count;}return 0;
}
const CtTool *ct_tool_at(int category, int family, int index) {
    int local=0;const FamilyDef *def=NULL;
    for(size_t i=0;i<sizeof(families)/sizeof(families[0]);i++)if(families[i].category==category){if(local++==family){def=&families[i];break;}}
    if(!def||index<0||index>=def->tool_count)return NULL;
    if(!cache_ready){for(size_t i=0;i<tool_count&&i<100;i++){tool_cache[i].category=-1;tool_cache[i].family=-1;tool_cache[i].name=tool_names[i];}
        for(size_t f=0;f<sizeof(families)/sizeof(families[0]);f++)for(int j=0;j<families[f].tool_count;j++){int t=families[f].first_tool+j;tool_cache[t].category=families[f].category;tool_cache[t].family=(int)f;}
        cache_ready=1;}
    return &tool_cache[def->first_tool+index];
}

int ct_execute(int category, int family, int variant, const char *input, char *output, size_t output_size) {
    int local=0, family_index=-1;
    for(size_t i=0;i<sizeof(families)/sizeof(families[0]);i++)if(families[i].category==category){if(local++==family){family_index=(int)i;break;}}
    if(family_index<0||variant<0||variant>=families[family_index].tool_count)return fail(output,output_size,"Strumento o variante non trovato.");
    if(!require_input(input,output,output_size))return 0;
    int op=families[family_index].first_tool+variant;
    if(op<10)return run_text(op,input,output,output_size);
    if(op<20)return run_writing(op,input,output,output_size);
    if(op>=40&&op<50)return run_math(op,input,output,output_size);
    if(op>=50&&op<60)return run_dates(op,input,output,output_size);
    if(op>=60&&op<70)return run_colors(op,input,output,output_size);
    if(op>=70&&op<80)return run_codes(op,input,output,output_size);
    if(op>=80&&op<90)return run_security(op,input,output,output_size);
    if(op==20||op==21){if(op==20){if(!encode_base64((const unsigned char*)input,strlen(input),output,output_size))return fail(output,output_size,"Risultato troppo lungo.");return 1;}unsigned char bytes[2048];size_t n=0;if(!decode_base64(input,bytes,sizeof(bytes)-1,&n))return fail(output,output_size,"Base64 non valida.");bytes[n]='\0';return result(output,output_size,(char*)bytes);}
    if(op==22||op==23){if(!url_transform(input,output,output_size,op==23))return fail(output,output_size,"Codifica URL non valida o risultato troppo lungo.");return 1;}
    if(op==24||op==26){if(!escape_markup(input,output,output_size,op==26))return fail(output,output_size,"Risultato troppo lungo.");return 1;}
    if(op==25||op==27){if(!unescape_markup(input,output,output_size))return fail(output,output_size,"Entita markup non valida.");return 1;}
    if(op>=28&&op<=30){
        if(!json_valid(input))return fail(output,output_size,"JSON non valido o incompleto.");
        if(op==28)return json_pretty(input,output,output_size,1)?1:fail(output,output_size,"JSON non valido o risultato troppo lungo.");
        if(op==29)return json_pretty(input,output,output_size,0)?1:fail(output,output_size,"JSON non valido o risultato troppo lungo.");
        return result(output,output_size,"JSON valido.");
    }
    if(op==31||op==32||op==33||op==93||op==94||op==95||op==96||op==97||op==98||op==99)return run_json_data(op,input,output,output_size);
    if(op==34||op==35||op==36||op==90||op==91||op==92)return run_csv(op,input,output,output_size);
    if(op==37||op==38){size_t used=0;int comment=0,space=0;for(size_t i=0;input[i];i++){if(op==37&&input[i]=='/'&&input[i+1]=='*'){comment=1;i++;continue;}if(comment){if(input[i]=='*'&&input[i+1]=='/'){comment=0;i++;}continue;}char c=input[i];if(isspace((unsigned char)c)){space=1;continue;}if(space&&used&&strchr("{}:;,",c)==NULL&&strchr("{}:;,",output[used-1])==NULL&&!append(output,output_size,&used," ",1))return fail(output,output_size,"Risultato troppo lungo.");space=0;if(!append(output,output_size,&used,&c,1))return fail(output,output_size,"Risultato troppo lungo.");if(op==38&&c=='{'){if(!append(output,output_size,&used,"\n  ",3))return fail(output,output_size,"Risultato troppo lungo.");}if(op==38&&c==';'){if(!append(output,output_size,&used,"\n  ",3))return fail(output,output_size,"Risultato troppo lungo.");}}return 1;}
    if(op==39){char pattern[512],text[1536];if(!parse_pair(input,pattern,sizeof(pattern),text,sizeof(text)))return fail(output,output_size,"Inserisci regex e testo su righe separate.");regex_t re;int rc=regcomp(&re,pattern,REG_EXTENDED);if(rc)return fail(output,output_size,"Espressione regolare non valida.");regmatch_t match;rc=regexec(&re,text,1,&match,0);regfree(&re);return rc==0?resultf(output,output_size,"Corrispondenza alla posizione %d: %.*s",(int)match.rm_so,(int)(match.rm_eo-match.rm_so),text+match.rm_so):result(output,output_size,"Nessuna corrispondenza.");}
    if(op>=50&&op<60)return fail(output,output_size,"Operazione data non disponibile in questa build.");
    if(op>=80&&op<90)return fail(output,output_size,"Operazione crittografica non disponibile in questa build.");
    return fail(output,output_size,"Operazione non disponibile.");
}

const char *ct_guide_text(void) {
    return "GUIDA ALLA MOTOZAPPA\n\nSICUREZZA\nLeggi il manuale del modello. Usa scarpe robuste, protezione occhi e udito. Tieni lontani bambini e animali. Non intervenire con motore acceso.\n\nPRIMA DI AVVIARE\nControlla olio motore, carburante, filtro aria, bulloni, protezioni e arresto di emergenza. Lavora all'aperto, su terreno libero da pietre, cavi e radici.\n\nAVVIAMENTO\nMetti la trasmissione in folle, apri il rubinetto carburante, usa l'aria a motore freddo e avvia secondo il manuale. Lascia scaldare brevemente.\n\nLAVORO\nRegola la profondita per passaggi graduali. Cammina dietro la macchina, impugna entrambe le maniglie e mantieni una velocita controllata. Su pendenze, procedi trasversalmente solo se il manuale lo consente.\n\nARRESTO E MANUTENZIONE\nDisinnesta le frese, spegni il motore e attendi l'arresto completo. Scollega la candela prima della pulizia o manutenzione. Rimuovi terra con attrezzi non taglienti; non usare le mani vicino alle lame.\n\nRIMESSAGGIO\nSvuota o stabilizza il carburante secondo il manuale, pulisci e asciuga la macchina e conservala in luogo ventilato e sicuro.\n\nIn caso di dubbio, guasto o vibrazione anomala, spegni la macchina e rivolgiti a un tecnico qualificato.";
}

const char *ct_terms_text(void) {
    return "TERMINI DI UTILIZZO E PRIVACY\n\nCronoTools fornisce strumenti di utilita a scopo informativo. Verifica i risultati prima di usarli in processi importanti o decisioni critiche.\n\nELABORAZIONE LOCALE\nLe funzioni native sono progettate per elaborare i dati sul dispositivo. Non inserire informazioni che non desideri conservare nella schermata o esporre a chi usa il dispositivo.\n\nLIMITI\nIl software e fornito senza garanzie di disponibilita, accuratezza o idoneita a uno scopo specifico. L'utente resta responsabile dell'uso dei risultati e dei file.\n\nSICUREZZA\nGli strumenti di password e casualita non sostituiscono un gestore password o una revisione di sicurezza. Non usare hash veloci per memorizzare password.\n\nCONTATTI\nPer supporto e informazioni, consulta i canali ufficiali di CronoTools.";
}
