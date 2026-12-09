#ifndef MP3_H
#define MP3_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>

#define MAX_TEXT 1024

typedef struct {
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

#endif
