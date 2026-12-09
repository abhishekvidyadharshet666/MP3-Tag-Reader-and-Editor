#include "mp3.h"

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
