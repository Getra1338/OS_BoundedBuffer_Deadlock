#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "config.h"
#include "buffer.h"
#include "logger.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Desteklenen satırlar (boşluklar ve // sonrası yok sayılır):
 *   A[22]      A tamponunun boyutu
 *   t:20       çalışma süresi (saniye)
 *   P1>A       P1 üreticisi A'ya yazar
 *   A>C1       C1 tüketicisi A'dan okur
 *   B>C3>A     C3, B'den okuyup A'ya yazar (hibrit)
 *   P1:2       P1'in aralığı (milisaniye)
 *   TERS:C3    C3 kilitleri ters sırada alır (lock_order_flag = 1, Deney 3)
 *
 * Dosya üç geçişte işlenir (tamponlar, bağlantılar, süreler); bu sayede
 * satırların dosyadaki sırası önemsizdir.
 */

#define MAX_LINE_LEN 256
#define MIN_THREADS 3               /* Şartname: en az 3 iş parçacığı */
#define DEFAULT_INTERVAL_MS 10      /* Süre satırı yoksa kullanılan aralık */
#define REVERSE_KEY "TERS"

/* Ayrıştırma geçişleri. */
typedef enum { PASS_BUFFERS, PASS_LINKS, PASS_TIMES } Pass;

/* Satır numarasıyla birlikte hata mesajı basar ve -1 döndürür. */
static int line_error(int line_no, const char *line, const char *reason) {
    fprintf(stderr, "[HATA] Config satir %d ('%s'): %s\n", line_no, line, reason);
    return -1;
}

/* Yorumu, boşlukları ve satır sonu karakterlerini yerinde temizler. */
static void clean_line(char *s) {
    char *comment = strstr(s, "//");
    char *out = s;

    if (comment != NULL) {
        *comment = '\0';
    }
    for (; *s != '\0'; s++) {
        if (!isspace((unsigned char)*s)) {
            *out++ = *s;
        }
    }
    *out = '\0';
}

/* Metnin tamamını pozitif tam sayıya çevirir; geçersizse -1 döndürür. */
static int parse_positive(const char *s) {
    char *end;
    long v;

    if (!isdigit((unsigned char)*s)) {
        return -1;
    }
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v <= 0 || v > INT_MAX) {
        return -1;
    }
    return (int)v;
}

/* Tek büyük harften oluşan metin tampon adıdır (ör. "A"). */
static int is_buffer_name(const char *s) {
    return isupper((unsigned char)s[0]) && s[1] == '\0';
}

/* 'P' veya 'C' ile başlayıp rakamla devam eden metin thread adıdır. */
static int is_thread_name(const char *s) {
    size_t len = strlen(s);

    return (s[0] == 'P' || s[0] == 'C') && len >= 2 &&
           len < MAX_THREAD_NAME_LEN && strspn(s + 1, "0123456789") == len - 1;
}

/* Tampon adının dizideki indeksini döndürür; yoksa BUF_NONE. */
static int find_buffer(const Config *cfg, char name) {
    int i;

    for (i = 0; i < cfg->num_buffers; i++) {
        if (cfg->buffers[i].name == name) {
            return i;
        }
    }
    return BUF_NONE;
}

/* Thread adının kaydını döndürür; yoksa NULL. */
static ThreadSpec *find_thread(const Config *cfg, const char *name) {
    int i;

    for (i = 0; i < cfg->num_threads; i++) {
        if (strcmp(cfg->threads[i].name, name) == 0) {
            return &cfg->threads[i];
        }
    }
    return NULL;
}

/* "A[22]" satırını işler ve tamponu oluşturur. */
static int parse_buffer(Config *cfg, char *line, int no, const char *raw) {
    size_t len = strlen(line);
    int capacity;

    if (!isupper((unsigned char)line[0]) || line[1] != '[' || line[len - 1] != ']') {
        return line_error(no, raw, "tampon tanimi A[22] biciminde olmali");
    }
    line[len - 1] = '\0';
    capacity = parse_positive(line + 2);
    if (capacity < 0) {
        return line_error(no, raw, "tampon boyutu pozitif tam sayi olmali");
    }
    if (find_buffer(cfg, line[0]) != BUF_NONE) {
        return line_error(no, raw, "tampon birden fazla tanimlanmis");
    }
    if (buffer_init(&cfg->buffers[cfg->num_buffers], cfg->num_buffers,
                    line[0], capacity) != 0) {
        return line_error(no, raw, "tampon olusturulamadi");
    }
    cfg->num_buffers++;
    return 0;
}

/* "P1>A", "A>C1" ve "B>C3>A" satırlarını işleyip thread kaydı ekler. */
static int parse_link(Config *cfg, char *line, int no, const char *raw) {
    const char *in = NULL;
    const char *out = NULL;
    const char *name;
    char *second = strchr(line, '>');
    char *third;
    ThreadSpec *ts;

    /* Satırı '>' işaretlerinden en fazla üç parçaya böl. */
    *second++ = '\0';
    third = strchr(second, '>');
    if (third != NULL) {
        *third++ = '\0';
    }

    if (third != NULL) {                     /* B>C3>A : hibrit */
        in = line;
        name = second;
        out = third;
    } else if (is_thread_name(line)) {       /* P1>A : üretici */
        name = line;
        out = second;
    } else {                                 /* A>C1 : tüketici */
        in = line;
        name = second;
    }

    if (!is_thread_name(name) || (in != NULL && !is_buffer_name(in)) ||
        (out != NULL && !is_buffer_name(out))) {
        return line_error(no, raw, "baglanti P1>A, A>C1 veya B>C3>A biciminde olmali");
    }
    /* Yalnızca tampona yazan thread 'P', tampondan okuyan thread 'C' olmalı. */
    if ((in == NULL) != (name[0] == 'P')) {
        return line_error(no, raw, "P yalnizca uretir, C mutlaka bir tampondan tuketir");
    }
    if (find_thread(cfg, name) != NULL) {
        return line_error(no, raw, "thread birden fazla tanimlanmis");
    }
    if (in != NULL && out != NULL && in[0] == out[0]) {
        return line_error(no, raw, "giris ve cikis tamponu ayni olamaz");
    }

    ts = &cfg->threads[cfg->num_threads];
    ts->id = cfg->num_threads;     /* Kimlik = dizi indeksi (dl_*, metrics_* için) */
    strcpy(ts->name, name);        /* Uzunluk is_thread_name ile sınandı */
    ts->type = (in == NULL) ? THREAD_PRODUCER
                            : (out == NULL) ? THREAD_CONSUMER : THREAD_HYBRID;
    ts->input_buf_idx = (in != NULL) ? find_buffer(cfg, in[0]) : BUF_NONE;
    ts->output_buf_idx = (out != NULL) ? find_buffer(cfg, out[0]) : BUF_NONE;
    ts->interval_ms = 0;           /* 0: süre satırı henüz görülmedi */
    ts->lock_order_flag = 0;

    if ((in != NULL && ts->input_buf_idx == BUF_NONE) ||
        (out != NULL && ts->output_buf_idx == BUF_NONE)) {
        return line_error(no, raw, "tanimlanmamis tampon kullanilmis");
    }
    cfg->num_threads++;
    return 0;
}

/* "t:20", "P1:2" ve "TERS:C3" satırlarını işler. */
static int parse_setting(Config *cfg, char *line, int no, const char *raw) {
    char *value = strchr(line, ':');
    ThreadSpec *ts;
    int number;

    *value++ = '\0';

    if (strcmp(line, REVERSE_KEY) == 0) {
        ts = find_thread(cfg, value);
        if (ts == NULL) {
            return line_error(no, raw, "tanimlanmamis thread");
        }
        ts->lock_order_flag = 1;
        return 0;
    }

    number = parse_positive(value);
    if (number < 0) {
        return line_error(no, raw, "sure pozitif tam sayi olmali");
    }
    if (strcmp(line, "t") == 0) {
        if (cfg->duration_sec != 0) {
            return line_error(no, raw, "t birden fazla tanimlanmis");
        }
        cfg->duration_sec = number;
        return 0;
    }

    ts = find_thread(cfg, line);
    if (ts == NULL) {
        return line_error(no, raw, "tanimlanmamis thread");
    }
    if (ts->interval_ms != 0) {
        return line_error(no, raw, "thread suresi birden fazla tanimlanmis");
    }
    ts->interval_ms = number;
    return 0;
}

/* Dosyayı baştan okur ve yalnızca verilen geçişe ait satırları işler. */
static int run_pass(FILE *fp, Config *cfg, Pass pass) {
    char line[MAX_LINE_LEN];
    char raw[MAX_LINE_LEN];
    int no = 0;

    rewind(fp);
    while (fgets(line, sizeof(line), fp) != NULL) {
        int rc = 0;

        no++;
        if (strchr(line, '\n') == NULL && !feof(fp)) {
            return line_error(no, "...", "satir cok uzun");
        }
        /* Bazı editörlerin dosya başına eklediği UTF-8 BOM'u atla. */
        if (no == 1 && strncmp(line, "\xEF\xBB\xBF", 3) == 0) {
            memmove(line, line + 3, strlen(line + 3) + 1);
        }
        clean_line(line);
        if (line[0] == '\0') {
            continue;
        }
        strcpy(raw, line);          /* Hata mesajı için bölünmemiş kopya */

        if (strchr(line, '>') != NULL) {
            rc = (pass == PASS_LINKS) ? parse_link(cfg, line, no, raw) : 0;
        } else if (strchr(line, '[') != NULL) {
            rc = (pass == PASS_BUFFERS) ? parse_buffer(cfg, line, no, raw) : 0;
        } else if (strchr(line, ':') != NULL) {
            rc = (pass == PASS_TIMES) ? parse_setting(cfg, line, no, raw) : 0;
        } else {
            rc = line_error(no, raw, "taninmayan satir");
        }
        if (rc != 0) {
            return rc;
        }
    }
    return ferror(fp) ? -1 : 0;
}

/* Dosyadaki satır sayısı, tampon ve thread sayıları için üst sınırdır. */
static size_t count_lines(FILE *fp) {
    size_t n = 1;
    int c;

    while ((c = fgetc(fp)) != EOF) {
        n += (c == '\n');
    }
    return n;
}

/* Okunan yapılandırmanın bütün olarak geçerli olduğunu denetler. */
static int validate(Config *cfg) {
    int i;

    if (cfg->num_buffers == 0) {
        fprintf(stderr, "[HATA] Config: en az bir tampon tanimlanmali.\n");
        return -1;
    }
    if (cfg->num_threads < MIN_THREADS) {
        fprintf(stderr, "[HATA] Config: en az %d thread gerekli, %d bulundu.\n",
                MIN_THREADS, cfg->num_threads);
        return -1;
    }
    if (cfg->duration_sec == 0) {
        fprintf(stderr, "[HATA] Config: calisma suresi (t:saniye) eksik.\n");
        return -1;
    }
    for (i = 0; i < cfg->num_threads; i++) {
        if (cfg->threads[i].interval_ms == 0) {
            fprintf(stderr, "[UYARI] Config: %s icin sure yok, %d ms kullaniliyor.\n",
                    cfg->threads[i].name, DEFAULT_INTERVAL_MS);
            cfg->threads[i].interval_ms = DEFAULT_INTERVAL_MS;
        }
    }
    return 0;
}

/*
 * Yapılandırmayı yükler. Tamponlar buffer_init ile burada kullanıma hazır hâle
 * getirilir; main'in ayrıca buffer_init çağırması gerekmez.
 */
int config_load(const char *filepath, Config *cfg) {
    FILE *fp;
    size_t max_items;
    int rc = -1;

    if (filepath == NULL || cfg == NULL) {
        return -1;
    }
    memset(cfg, 0, sizeof(*cfg));

    fp = fopen(filepath, "r");
    if (fp == NULL) {
        fprintf(stderr, "[HATA] Config dosyasi acilamadi: %s (%s)\n",
                filepath, strerror(errno));
        return -1;
    }

    /* Diziler baştan yeterli boyutta ayrılır; realloc ile taşınmaları mutex
     * içeren Buffer yapılarını bozardı. */
    max_items = count_lines(fp);
    cfg->buffers = calloc(max_items, sizeof(Buffer));
    cfg->threads = calloc(max_items, sizeof(ThreadSpec));

    if (cfg->buffers == NULL || cfg->threads == NULL) {
        fprintf(stderr, "[HATA] Config: bellek ayrilamadi.\n");
    } else if (run_pass(fp, cfg, PASS_BUFFERS) == 0 &&
               run_pass(fp, cfg, PASS_LINKS) == 0 &&
               run_pass(fp, cfg, PASS_TIMES) == 0) {
        rc = validate(cfg);
    }
    fclose(fp);

    if (rc != 0) {
        config_free(cfg);
        return -1;
    }
    logger_set_threads(cfg->threads, cfg->num_threads);
    return 0;
}

/* Tamponları yok eder, dizileri serbest bırakır; çift çağrı güvenlidir. */
void config_free(Config *cfg) {
    int i;

    if (cfg == NULL) {
        return;
    }
    logger_set_threads(NULL, 0);
    for (i = 0; i < cfg->num_buffers; i++) {
        buffer_destroy(&cfg->buffers[i]);
    }
    free(cfg->buffers);
    free(cfg->threads);
    memset(cfg, 0, sizeof(*cfg));
}

/* Yapılandırma özetini standart çıktıya yazdırır. */
void config_print(const Config *cfg) {
    static const char *const type_names[] = { "Uretici", "Tuketici", "Hibrit" };
    int i;

    if (cfg == NULL) {
        return;
    }
    printf("=== Yapilandirma ===\n");
    printf("Sure: %d sn | Tampon: %d | Thread: %d\n",
           cfg->duration_sec, cfg->num_buffers, cfg->num_threads);
    for (i = 0; i < cfg->num_buffers; i++) {
        printf("  Tampon %c [%d]\n", cfg->buffers[i].name, cfg->buffers[i].capacity);
    }
    for (i = 0; i < cfg->num_threads; i++) {
        const ThreadSpec *ts = &cfg->threads[i];
        char in = (ts->input_buf_idx != BUF_NONE) ? cfg->buffers[ts->input_buf_idx].name : '-';
        char out = (ts->output_buf_idx != BUF_NONE) ? cfg->buffers[ts->output_buf_idx].name : '-';

        printf("  %-4s %-8s giris:%c cikis:%c aralik:%d ms%s\n",
               ts->name, type_names[ts->type], in, out, ts->interval_ms,
               ts->lock_order_flag ? " [ters kilit sirasi]" : "");
    }
    printf("====================\n");
}
