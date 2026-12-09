MP3 TAG READER - COMPLETE C PROJECT
===================================

This implementation is based on the supplied Emertxe MP3 Tag Reader SRS
and the supplied ID3v2.3 specification.

FILES
-----
main.c       Command-line menu/options
mp3.h        Structures and function declarations
mp3.c        ID3v1/1.1, ID3v2.2, ID3v2.3 reader and editor logic
Makefile     Build file

SUPPORTED
---------
1. ID3v1.0
2. ID3v1.1
3. ID3v2.2
4. ID3v2.3

ID3v2.4 is detected but intentionally reported as unsupported, as required
by the supplied SRS.

FEATURES
--------
-h  Help
-v  Display ID3 version
-r  Read and display tags
-e  Edit common ID3v2.3 text tags
-x  Extract album art from ID3v2.3 APIC frame
-d  Delete ID3v2 + ID3v1 tags

BUILD
-----
Linux:
    make

or:
    gcc -Wall -Wextra -std=c11 -O2 main.c mp3.c -o mp3_tag_reader

RUN
---
    ./mp3_tag_reader -h
    ./mp3_tag_reader -v song.mp3
    ./mp3_tag_reader -r song.mp3
    ./mp3_tag_reader -e song.mp3
    ./mp3_tag_reader -x song.mp3 cover.jpg
    ./mp3_tag_reader -d song.mp3

IMPORTANT
---------
The supplied SRS says the application should display all metadata and
mentions tag editing as an additional/extended feature. This project focuses
on the commonly used textual frames and album art.

For a college/project demonstration, test on copies of MP3 files. The edit
and delete functions rewrite the MP3 file.

EDIT LIMITATION
---------------
The editor intentionally rebuilds the common ID3v2.3 frames:
TIT2 - title
TPE1 - artist
TALB - album
TYER - year
TRCK - track
COMM - comment

It does not preserve every uncommon frame when editing. If a file contains
other ID3v2.3 frames, make a backup before using -e.

SUGGESTED TEST CASES
--------------------
1. MP3 with ID3v1.1
2. MP3 with ID3v2.2
3. MP3 with ID3v2.3
4. MP3 without any tag
5. MP3 with APIC album art
6. ID3v2.4 file to verify unsupported-version handling
