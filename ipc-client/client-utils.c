#include "client-utils.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// inspired by dwm's gettextprop()
char* read_window_property(Display* dpy, Window window, Atom atom) {
    char* result = NULL;
    char** list = NULL;
    int n = 0;
    XTextProperty prop;

    // A single request returns only a limited part of a long property, and
    // XGetTextProperty() silently drops everything beyond 4 MiB. So read
    // the plain string types in pieces.
    Atom type = None;
    int format = 0;
    unsigned long items = 0, bytes_after = 0;
    unsigned char* data = NULL;
    size_t len = 0;
    long offset = 0; // in units of 4 bytes
    const long piece = 1 << 18; // 1 MiB
    Atom utf8 = XInternAtom(dpy, "UTF8_STRING", False);
    do {
        if (Success != XGetWindowProperty(dpy, window, atom, offset, piece,
                False, AnyPropertyType, &type, &format, &items,
                &bytes_after, &data)) {
            free(result);
            return NULL;
        }
        if (format != 8 || (type != XA_STRING && type != utf8)) {
            // not present, or needs conversion: see below
            if (data) {
                XFree(data);
            }
            free(result);
            result = NULL;
            break;
        }
        char* longer = realloc(result, len + items + 1);
        if (!longer) {
            XFree(data);
            free(result);
            return NULL;
        }
        result = longer;
        memcpy(result + len, data, items);
        len += items;
        result[len] = '\0';
        offset += items / 4;
        XFree(data);
    } while (bytes_after > 0 && items >= 4);
    if (result) {
        return result;
    }

    if (0 == XGetTextProperty(dpy, window, &prop, atom)) {
        return NULL;
    }
    // convert text property to a gstring
    if (prop.encoding == XA_STRING
        || prop.encoding == XInternAtom(dpy, "UTF8_STRING", False)) {
        result = strdup((char*)prop.value);
    } else {
        if (XmbTextPropertyToTextList(dpy, &prop, &list, &n) >= Success
            && n > 0 && *list)
        {
            result = strdup((char*)*list);
            XFreeStringList(list);
        }
    }
    XFree(prop.value);
    return result;
}

// duplicates an argument-vector
char** argv_duplicate(int argc, char** argv) {
    if (argc <= 0) {
        return NULL;
    }
    char** new_argv = malloc(sizeof(char*) * argc);
    if (!new_argv) {
        fprintf(stderr, "cannot malloc - there is no memory available\n");
        exit(EXIT_FAILURE);
    }
    int i;
    for (i = 0; i < argc; i++) {
        new_argv[i] = strdup(argv[i]);
    }
    return new_argv;
}

// frees all entries in argument-vector and then the vector itself
void argv_free(int argc, char** argv) {
    if (argc <= 0) {
        return;
    }
    int i;
    for (i = 0; i < argc; i++) {
        free(argv[i]);
    }
    free(argv);
}

// static bool read_char_from_stream(FILE* stream, char* ch) {
//     int c = fgetc(stream);
//     if (c == EOF) {
//         return false;
//     }
//     // re-interpret the 'int' from fgetc() as a signed char:
//     char c_signed = (char) ((c > CHAR_MAX) ? (c - (UCHAR_MAX + 1)) : c);
//     *ch = c_signed;
//     return true;
// }

// read one byte, return false on end of file or on an error
static bool read_char_from_fd(int fd, char* ch) {
    while (true) {
        ssize_t count = read(fd, ch, sizeof(*ch));
        if (count == -1 && errno == EINTR) {
            continue;
        }
        return count == sizeof(*ch);
    }
}

char* read_until_null_byte(int fd) {
    size_t alloclen = 10;
    char* buf = malloc(sizeof(char) * alloclen);
    if (!buf) {
        return NULL;
    }
    size_t next_pos = 0; // where to write the next byte to
    while (true) {
        char ch;
        // bool suc = read_char_from_stream(stream, &ch);
        bool suc = read_char_from_fd(fd, &ch);
        if (!suc) {
            free(buf);
            return NULL;
        }
        // make sure that buf[next_pos] is in range
        if (next_pos >= alloclen) {
            alloclen += 10;
            char* new_buf = realloc(buf, alloclen);
            if (!new_buf) {
                free(buf);
                return NULL;
            }
            buf = new_buf;
        }
        buf[next_pos] = ch;
        next_pos++;
        if (ch == '\0') {
            // if this was the terminating null byte,
            // then stop scanning
            break;
        }
    }
    return buf;
}

// returns NULL if out of memory
ArgList* arglist_new() {
    ArgList* argv = malloc(sizeof(ArgList));
    if (!argv) {
        return NULL;
    }
    argv->alloc_length = 20;
    argv->data = malloc(sizeof(char*) * argv->alloc_length);
    if (!argv->data) {
        free(argv);
        return NULL;
    }
    argv->null_index = 0;
    argv->data[0] = NULL;
    return argv;
}

// returns false if out of memory; then, the token is freed
bool arglist_push_with_ownership(ArgList* argv, char* token) {
    if (argv->null_index + 1 >= argv->alloc_length) {
        size_t new_length = argv->alloc_length + 10;
        char** new_data = realloc(argv->data, sizeof(char*) * new_length);
        if (!new_data) {
            free(token);
            return false;
        }
        argv->data = new_data;
        argv->alloc_length = new_length;
    }
    argv->data[argv->null_index] = token;
    argv->null_index++;
    argv->data[argv->null_index] = NULL;
    return true;
}

void arglist_free(ArgList* argv) {
    for (size_t i = 0; i < argv->null_index; i++) {
        free(argv->data[i]);
    }
    free(argv->data);
    free(argv);
}
