
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#define MAX_TEXT 1024

typedef struct 
{
    char title[MAX_TEXT];
    char artist[MAX_TEXT];
    char album[MAX_TEXT];
    char year[16];
    char comment[MAX_TEXT];
    char genre[MAX_TEXT];
    char track[16];
    char version[32];
} MP3Tag;

int show_version(const char *file);
int read_tags(const char *file);
int edit_tags(const char *file);
int extract_album_art(const char *file, const char *out);
int delete_tags(const char *file);



/* ---------- Utility functions ---------- */

static uint32_t be32(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | p[3];
}

static uint32_t synchsafe(const unsigned char *p)
{
    return ((uint32_t)(p[0] & 0x7f) << 21) |
           ((uint32_t)(p[1] & 0x7f) << 14) |
           ((uint32_t)(p[2] & 0x7f) << 7) | (p[3] & 0x7f);
}
 
static void put_be32(unsigned char *p, uint32_t n)
{
    p[0] = (n >> 24) & 255;
    p[1] = (n >> 16) & 255;
    p[2] = (n >> 8) & 255;
    p[3] = n & 255;
}

static void put_synchsafe(unsigned char *p, uint32_t n)
{
    p[0] = (n >> 21) & 0x7f;
    p[1] = (n >> 14) & 0x7f;
    p[2] = (n >> 7) & 0x7f;
    p[3] = n & 0x7f;
}

static void trim(char *s)
{
    int n;
    while (*s && (unsigned char)*s <= ' ')
        memmove(s, s + 1, strlen(s));
    n = (int)strlen(s);
    while (n > 0 && (unsigned char)s[n - 1] <= ' ')
        s[--n] = 0;
}

static void copy_text(char *dst, size_t n, const unsigned char *src, size_t len)
{
    size_t i = 0;
    while (i < len && i + 1 < n) {
        unsigned char c = src[i];
        if (c == 0) break;
        dst[i++] = (c >= 32 || c == '\t') ? c : '?';
    }
    dst[i] = 0;
    trim(dst);
}

static void decode_text(char *dst, size_t n, const unsigned char *src, size_t len)
{
    size_t i = 1, j = 0;
    int enc;

    if (!len) 
    {
        dst[0] = 0;
        return;
    }

    enc = src[0];

    if (enc == 0 || enc == 3) 
    {
        while (i < len && j + 1 < n) 
        {
            if (src[i] == 0) break;
            dst[j++] = (src[i] >= 32 || src[i] == '\t') ? src[i] : '?';
            i++;
        }
    } else {

        /* UTF-16: skip BOM, take printable low bytes */

        if (i + 1 < len && ((src[i] == 0xff && src[i+1] == 0xfe) ||
                            (src[i] == 0xfe && src[i+1] == 0xff)))
            i += 2;

        while (i + 1 < len && j + 1 < n) {
            unsigned char a = src[i], b = src[i + 1];
            if (a == 0 && b == 0) break;
            if (enc == 1) {
                unsigned char c = (src[0] == 1 && a == 0) ? b : a;
                dst[j++] = (c >= 32 || c == '\t') ? c : '?';
            } else {
                dst[j++] = (a >= 32 || a == '\t') ? a : '?';
            }
            i += 2;
        }
    }
    dst[j] = 0;
    trim(dst);
}

static const char *genre_name(unsigned char g)
{
    static const char *genres[] = {
        "Blues","Classic Rock","Country","Dance","Disco","Funk","Grunge",
        "Hip-Hop","Jazz","Metal","New Age","Oldies","Other","Pop","R&B",
        "Rap","Reggae","Rock","Techno","Industrial","Alternative","Ska",
        "Death Metal","Pranks","Soundtrack","Euro-Techno","Ambient","Trip-Hop",
        "Vocal","Jazz+Funk","Fusion","Trance","Classical","Instrumental",
        "Acid","House","Game","Sound Clip","Gospel","Noise","AlternRock",
        "Bass","Soul","Punk","Space","Meditative","Instrumental Pop",
        "Instrumental Rock","Ethnic","Gothic","Darkwave","Techno-Industrial",
        "Electronic","Pop-Folk","Eurodance","Dream","Southern Rock","Comedy",
        "Cult","Gangsta","Top 40","Christian Rap","Pop/Funk","Jungle",
        "Native American","Cabaret","New Wave","Psychadelic","Rave","Showtunes",
        "Trailer","Lo-Fi","Tribal","Acid Punk","Acid Jazz","Polka","Retro",
        "Musical","Rock & Roll","Hard Rock"
    };
    if (g < sizeof(genres) / sizeof(genres[0]))
        return genres[g];
    return "Unknown";
}

static void clear_tag(MP3Tag *t)
{
    memset(t, 0, sizeof(*t));
}

static int read_file(const char *name, unsigned char **data, long *size)
{
    FILE *fp;
    long n;

    fp = fopen(name, "rb");
    if (!fp) {
        perror(name);
        return 0;
    }

    fseek(fp, 0, SEEK_END);
    n = ftell(fp);
    rewind(fp);

    if (n < 0) {
        fclose(fp);
        return 0;
    }

    *data = (unsigned char *)malloc((size_t)n);
    if (!*data) {
        fclose(fp);
        return 0;
    }

    if (n && fread(*data, 1, (size_t)n, fp) != (size_t)n) {
        free(*data);
        fclose(fp);
        return 0;
    }

    fclose(fp);
    *size = n;
    return 1;
}

static int write_file(const char *name, const unsigned char *data, size_t size)
{
    FILE *fp = fopen(name, "wb");
    if (!fp) {
        perror(name);
        return 0;
    }
    if (size && fwrite(data, 1, size, fp) != size) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    return 1;
}

/* ---------- ID3 detection ---------- */

static int id3v2_header(const unsigned char *d, size_t n, int *ver, size_t *tag_size)
{
    if (n < 10 || memcmp(d, "ID3", 3))
        return 0;

    *ver = d[3];
    *tag_size = 10 + synchsafe(d + 6);

    if (*tag_size > n)
        *tag_size = n;

    return 1;
}

static int id3v1_offset(const unsigned char *d, size_t n)
{
    if (n >= 128 && !memcmp(d + n - 128, "TAG", 3))
        return (int)(n - 128);
    return -1;
}

/* ---------- ID3v1 ---------- */

static void read_v1(const unsigned char *d, size_t n, MP3Tag *t)
{
    int off = id3v1_offset(d, n);
    unsigned char g;

    if (off < 0) return;

    copy_text(t->title, sizeof(t->title), d + off + 3, 30);
    copy_text(t->artist, sizeof(t->artist), d + off + 33, 30);
    copy_text(t->album, sizeof(t->album), d + off + 63, 30);
    copy_text(t->year, sizeof(t->year), d + off + 93, 4);

    /* ID3v1.1 has track at byte 126 when comment byte 28 is zero. */
    if (d[off + 125] == 0 && d[off + 126] != 0) {
        copy_text(t->comment, sizeof(t->comment), d + off + 97, 28);
        snprintf(t->track, sizeof(t->track), "%u", d[off + 126]);
    } else {
        copy_text(t->comment, sizeof(t->comment), d + off + 97, 30);
    }

    g = d[off + 127];
    snprintf(t->genre, sizeof(t->genre), "%u (%s)", g, genre_name(g));
}

/* ---------- ID3v2.2 / 2.3 frames ---------- */

static void print_frame_text(const char *id, const char *value)
{
    if (value[0])
        printf("%-12s : %s\n", id, value);
}

static void handle_apic(const unsigned char *p, size_t sz)
{
    size_t i = 1;
    char mime[128] = "";
    unsigned char pic_type = 0;
    size_t desc_start;

    if (sz < 5) return;

    while (i < sz && p[i] && i + 1 < sizeof(mime)) {
        mime[i - 1] = (char)p[i];
        i++;
    }
    mime[i - 1] = 0;
    i++;

    if (i < sz) pic_type = p[i++];
    desc_start = i;

    if (i < sz && p[0] == 0) {
        while (i < sz && p[i]) i++;
    } else {
        while (i + 1 < sz && !(p[i] == 0 && p[i+1] == 0)) i += 2;
        if (i + 1 < sz) i += 2;
    }

    printf("Album Art   : %s, picture type %u, size %zu bytes\n",
           mime[0] ? mime : "unknown", pic_type,
           (desc_start <= sz) ? sz - desc_start : 0);
}

static void read_v22(const unsigned char *d, size_t n, MP3Tag *t)
{
    size_t pos = 10;
    size_t end = 10 + synchsafe(d + 6);

    if (end > n) end = n;

    while (pos + 6 <= end) {
        char id[4];
        uint32_t sz;

        memcpy(id, d + pos, 3);
        id[3] = 0;
        sz = ((uint32_t)d[pos+3] << 16) |
             ((uint32_t)d[pos+4] << 8) | d[pos+5];

        pos += 6;
        if (!id[0] || id[0] == 0x00 || pos + sz > end)
            break;

        if (!strcmp(id, "TT2"))
            decode_text(t->title, sizeof(t->title), d + pos, sz);
        else if (!strcmp(id, "TP1"))
            decode_text(t->artist, sizeof(t->artist), d + pos, sz);
        else if (!strcmp(id, "TAL"))
            decode_text(t->album, sizeof(t->album), d + pos, sz);
        else if (!strcmp(id, "TYE"))
            decode_text(t->year, sizeof(t->year), d + pos, sz);
        else if (!strcmp(id, "COM"))
            decode_text(t->comment, sizeof(t->comment), d + pos, sz);
        else if (!strcmp(id, "TRK"))
            decode_text(t->track, sizeof(t->track), d + pos, sz);
        else if (!strcmp(id, "PIC"))
            printf("Album Art   : embedded image frame (PIC), size %u bytes\n", sz);

        pos += sz;
    }
}

static void read_v23(const unsigned char *d, size_t n, MP3Tag *t)
{
    size_t pos = 10;
    size_t end = 10 + synchsafe(d + 6);

    if (end > n) end = n;

    if (d[5] & 0x40) {
        if (pos + 4 <= end) {
            uint32_t ex = be32(d + pos);
            pos += 4 + ex;
            if (pos > end) pos = end;
        }
    }

    while (pos + 10 <= end) {
        char id[5];
        uint32_t sz;
        memcpy(id, d + pos, 4);
        id[4] = 0;
        sz = be32(d + pos + 4);
        pos += 10;

        if (!id[0] || id[0] == 0x00 || pos + sz > end)
            break;

        if (!strcmp(id, "TIT2"))
            decode_text(t->title, sizeof(t->title), d + pos, sz);
        else if (!strcmp(id, "TPE1"))
            decode_text(t->artist, sizeof(t->artist), d + pos, sz);
        else if (!strcmp(id, "TALB"))
            decode_text(t->album, sizeof(t->album), d + pos, sz);
        else if (!strcmp(id, "TYER"))
            decode_text(t->year, sizeof(t->year), d + pos, sz);
        else if (!strcmp(id, "TRCK"))
            decode_text(t->track, sizeof(t->track), d + pos, sz);
        else if (!strcmp(id, "COMM")) {
            /* COMM: encoding + language + short description + text */
            if (sz > 4) {
                size_t p = 4;
                if (d[pos] == 0 || d[pos] == 3) {
                    while (p < sz && d[pos+p]) p++;
                    if (p < sz) p++;
                } else {
                    while (p + 1 < sz &&
                           !(d[pos+p] == 0 && d[pos+p+1] == 0)) p += 2;
                    if (p + 1 < sz) p += 2;
                }
                decode_text(t->comment, sizeof(t->comment), d + pos + p, sz - p);
            }
        } else if (!strcmp(id, "APIC")) {
            handle_apic(d + pos, sz);
        }

        pos += sz;
    }
}

/* ---------- Public read functions ---------- */

int show_version(const char *file)
{
    unsigned char *d;
    long n;
    int v;
    size_t sz;

    if (!read_file(file, &d, &n)) return 1;

    if (id3v2_header(d, (size_t)n, &v, &sz)) {
        if (v == 4)
            printf("ID3 Version : ID3v2.4 (not supported by this project)\n");
        else
            printf("ID3 Version : ID3v2.%d\n", v);
    } else if (id3v1_offset(d, (size_t)n) >= 0) {
        int off = id3v1_offset(d, (size_t)n);
        printf("ID3 Version : ID3v1.%s\n",
               (d[off+125] == 0 && d[off+126] != 0) ? "1" : "0");
    } else {
        printf("ID3 Version : No ID3 tag found\n");
        free(d);
        return 1;
    }

    free(d);
    return 0;
}

static void display(const MP3Tag *t)
{
    printf("\n---------------- MP3 TAG INFORMATION ----------------\n");
    printf("Version     : %s\n", t->version);
    print_frame_text("Title", t->title);
    print_frame_text("Artist", t->artist);
    print_frame_text("Album", t->album);
    print_frame_text("Year", t->year);
    print_frame_text("Track", t->track);
    print_frame_text("Comment", t->comment);
    print_frame_text("Genre", t->genre);
    printf("-------------------------------------------------------\n");
}

int read_tags(const char *file)
{
    unsigned char *d;
    long n;
    int v;
    size_t sz;
    MP3Tag t;

    clear_tag(&t);

    if (!read_file(file, &d, &n)) return 1;

    if (id3v2_header(d, (size_t)n, &v, &sz)) {
        if (v == 4) {
            printf("Error: ID3v2.4 is not supported.\n");
            free(d);
            return 1;
        }

        snprintf(t.version, sizeof(t.version), "ID3v2.%d", v);

        if (v == 2)
            read_v22(d, (size_t)n, &t);
        else if (v == 3)
            read_v23(d, (size_t)n, &t);
        else {
            printf("Error: Unsupported ID3v2 version.\n");
            free(d);
            return 1;
        }
    } else if (id3v1_offset(d, (size_t)n) >= 0) {
        int off = id3v1_offset(d, (size_t)n);
        snprintf(t.version, sizeof(t.version), "ID3v1.%s",
                 (d[off+125] == 0 && d[off+126] != 0) ? "1" : "0");
        read_v1(d, (size_t)n, &t);
    } else {
        printf("Error: ID3 tag not found.\n");
        free(d);
        return 1;
    }

    display(&t);
    free(d);
    return 0;
}

/* ---------- Editing ID3v2.3 ---------- */

static void input_line(const char *prompt, char *buf, size_t n)
{
    printf("%s", prompt);
    if (!fgets(buf, n, stdin)) {
        buf[0] = 0;
        return;
    }
    buf[strcspn(buf, "\n")] = 0;
}

static size_t make_text_frame(unsigned char *out, const char *id, const char *text)
{
    size_t len = strlen(text) + 1;
    memcpy(out, id, 4);
    put_be32(out + 4, (uint32_t)len);
    out[8] = out[9] = 0;
    out[10] = 3;                 /* UTF-8 */
    memcpy(out + 11, text, len - 1);
    return 10 + len;
}

static void get_edit_values(MP3Tag *t)
{
    char b[MAX_TEXT];

    printf("\nPress ENTER to keep the old value.\n");

    printf("Title   [%s]: ", t->title);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->title, b);
    }

    printf("Artist  [%s]: ", t->artist);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->artist, b);
    }

    printf("Album   [%s]: ", t->album);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->album, b);
    }

    printf("Year    [%s]: ", t->year);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->year, b);
    }

    printf("Track   [%s]: ", t->track);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->track, b);
    }

    printf("Comment [%s]: ", t->comment);
    if (fgets(b, sizeof(b), stdin)) {
        b[strcspn(b, "\n")] = 0;
        if (b[0]) strcpy(t->comment, b);
    }
}

/*
 * Rebuilds an ID3v2.3 tag using the common editable frames.
 * The old tag is replaced, while the MPEG/audio bytes are kept.
 */
static int rebuild_v23(const char *file, const unsigned char *d, size_t n,
                       const MP3Tag *t)
{
    size_t oldtag = 0, audio;
    int v;
    unsigned char *frames, *out;
    size_t cap = 8192, used = 0, len;
    FILE *fp;

    if (!id3v2_header(d, n, &v, &oldtag) || v != 3) {
        printf("Editing currently supports an existing ID3v2.3 tag.\n");
        return 1;
    }

    frames = (unsigned char *)malloc(cap);
    if (!frames) return 1;

    if (t->title[0]) {
        len = make_text_frame(frames + used, "TIT2", t->title);
        used += len;
    }
    if (t->artist[0]) {
        len = make_text_frame(frames + used, "TPE1", t->artist);
        used += len;
    }
    if (t->album[0]) {
        len = make_text_frame(frames + used, "TALB", t->album);
        used += len;
    }
    if (t->year[0]) {
        len = make_text_frame(frames + used, "TYER", t->year);
        used += len;
    }
    if (t->track[0]) {
        len = make_text_frame(frames + used, "TRCK", t->track);
        used += len;
    }

    /*
     * COMM frame: encoding + language + empty short description + text.
     * UTF-8 (3), "eng", zero, then text.
     */
    if (t->comment[0]) {
        size_t textlen = strlen(t->comment);
        size_t body = 4 + 1 + textlen;
        memcpy(frames + used, "COMM", 4);
        put_be32(frames + used + 4, (uint32_t)body);
        frames[used + 8] = frames[used + 9] = 0;
        frames[used + 10] = 3;
        memcpy(frames + used + 11, "eng", 3);
        frames[used + 14] = 0;
        memcpy(frames + used + 15, t->comment, textlen);
        used += 10 + body;
    }

    if (used + 10 > cap) {
        free(frames);
        return 1;
    }

    /* Keep enough padding so later edits fit reasonably often. */
    {
        size_t padding = 1024;
        size_t tagbody = used + padding;
        out = (unsigned char *)calloc(1, 10 + tagbody + (n - oldtag));
        if (!out) {
            free(frames);
            return 1;
        }

        memcpy(out, "ID3", 3);
        out[3] = 3;
        out[4] = 0;
        out[5] = 0;
        put_synchsafe(out + 6, (uint32_t)tagbody);
        memcpy(out + 10, frames, used);

        audio = n - oldtag;
        memcpy(out + 10 + tagbody, d + oldtag, audio);

        fp = fopen(file, "wb");
        if (!fp) {
            perror(file);
            free(frames);
            free(out);
            return 1;
        }

        fwrite(out, 1, 10 + tagbody + audio, fp);
        fclose(fp);
        free(frames);
        free(out);
    }

    printf("Tags updated successfully.\n");
    return 0;
}

int edit_tags(const char *file)
{
    unsigned char *d;
    long n;
    int v;
    size_t sz;
    MP3Tag t;

    clear_tag(&t);

    if (!read_file(file, &d, &n)) return 1;

    if (!id3v2_header(d, (size_t)n, &v, &sz) || v != 3) {
        printf("Error: Edit operation requires an existing ID3v2.3 tag.\n");
        printf("Use a tagger to create ID3v2.3 first, or extend rebuild_v23()\n");
        printf("to create a new tag when no ID3v2.3 header exists.\n");
        free(d);
        return 1;
    }

    snprintf(t.version, sizeof(t.version), "ID3v2.3");
    read_v23(d, (size_t)n, &t);
    display(&t);
    get_edit_values(&t);

    v = rebuild_v23(file, d, (size_t)n, &t);
    free(d);
    return v;
}

/* ---------- Album art extraction ---------- */

static int extract_apic_v23(const unsigned char *d, size_t n, const char *out)
{
    size_t pos = 10, end = 10 + synchsafe(d + 6);

    if (end > n) end = n;

    while (pos + 10 <= end) {
        char id[5];
        uint32_t sz;

        memcpy(id, d + pos, 4);
        id[4] = 0;
        sz = be32(d + pos + 4);
        pos += 10;

        if (!id[0] || pos + sz > end) break;

        if (!strcmp(id, "APIC") && sz > 5) {
            size_t p = 1, image_start;
            const char *ext = ".bin";
            FILE *fp;

            while (p < sz && d[pos+p]) p++;
            if (p >= sz) break;
            p++;

            if (p >= sz) break;

            if (!memcmp(d + pos + p, "image/jpeg", 10)) ext = ".jpg";
            else if (!memcmp(d + pos + p, "image/png", 9)) ext = ".png";

            p++;
            if (p >= sz) break;

            p++; /* picture type */

            if (d[pos] == 0 || d[pos] == 3) {
                while (p < sz && d[pos+p]) p++;
                if (p < sz) p++;
            } else {
                while (p + 1 < sz &&
                       !(d[pos+p] == 0 && d[pos+p+1] == 0)) p += 2;
                if (p + 1 < sz) p += 2;
            }

            image_start = p;
            if (image_start >= sz) break;

            fp = fopen(out, "wb");
            if (!fp) {
                perror(out);
                return 1;
            }
            fwrite(d + pos + image_start, 1, sz - image_start, fp);
            fclose(fp);

            printf("Album art extracted: %s (%u bytes)\n", out,
                   (unsigned)(sz - image_start));
            (void)ext;
            return 0;
        }

        pos += sz;
    }

    printf("Error: APIC album-art frame not found.\n");
    return 1;
}

int extract_album_art(const char *file, const char *out)
{
    unsigned char *d;
    long n;
    int v;
    size_t sz;
    int ret;

    if (!read_file(file, &d, &n)) return 1;

    if (!id3v2_header(d, (size_t)n, &v, &sz)) {
        printf("Error: No ID3v2 tag found.\n");
        free(d);
        return 1;
    }

    if (v == 4) {
        printf("Error: ID3v2.4 is not supported.\n");
        free(d);
        return 1;
    }

    if (v == 3)
        ret = extract_apic_v23(d, (size_t)n, out);
    else {
        printf("Error: Album-art extraction is implemented for ID3v2.3.\n");
        ret = 1;
    }

    free(d);
    return ret;
}

/* ---------- Delete tags ---------- */

int delete_tags(const char *file)
{
    unsigned char *d, *out;
    long n;
    size_t start = 0, end;
    int v;
    size_t v2size;
    int v1off;

    if (!read_file(file, &d, &n)) return 1;

    end = (size_t)n;

    if (id3v2_header(d, end, &v, &v2size)) {
        if (v == 4) {
            printf("Error: ID3v2.4 deletion is not supported.\n");
            free(d);
            return 1;
        }
        start = v2size;
    }

    v1off = id3v1_offset(d, end);
    if (v1off >= 0 && (size_t)v1off >= start)
        end = (size_t)v1off;

    if (start > end) {
        free(d);
        return 1;
    }

    out = (unsigned char *)malloc(end - start);
    if (!out) {
        free(d);
        return 1;
    }

    memcpy(out, d + start, end - start);

    if (!write_file(file, out, end - start)) {
        free(d);
        free(out);
        return 1;
    }

    free(d);
    free(out);
    printf("All supported ID3 tag data deleted successfully.\n");
    return 0;
}


static void usage(const char *p)
{
    printf("\nMP3 Tag Reader / Editor\n");
    printf("Usage:\n");
    printf("  %s -h\n", p);
    printf("  %s -v file.mp3          Display ID3 version\n", p);
    printf("  %s -r file.mp3          Read and display tags\n", p);
    printf("  %s -e file.mp3          Edit common tags\n", p);
    printf("  %s -x file.mp3 out.jpg  Extract album art\n", p);
    printf("  %s -d file.mp3          Delete ID3v2 and ID3v1 tags\n", p);
    printf("\nSupported: ID3v1, ID3v1.1, ID3v2.2 and ID3v2.3\n");
    printf("ID3v2.4 is detected and reported as unsupported.\n\n");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage(argv[0]);
        return 0;
    }

    if (!strcmp(argv[1], "-h")) {
        usage(argv[0]);
        return 0;
    }

    if (!strcmp(argv[1], "-v") && argc == 3) {
        return show_version(argv[2]);
    }

    if (!strcmp(argv[1], "-r") && argc == 3) {
        return read_tags(argv[2]);
    }

    if (!strcmp(argv[1], "-e") && argc == 3) {
        return edit_tags(argv[2]);
    }

    if (!strcmp(argv[1], "-x") && argc == 4) {
        return extract_album_art(argv[2], argv[3]);
    }

    if (!strcmp(argv[1], "-d") && argc == 3) {
        return delete_tags(argv[2]);
    }

    usage(argv[0]);
    return 1;
}