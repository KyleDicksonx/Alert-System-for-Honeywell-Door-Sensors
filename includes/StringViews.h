// SPDX-License-Identifier: MIT
/* Kyle Dickson (@KyleDicksonx)
 */
#ifndef STRING_VIEW_H
#define STRING_VIEW_H

#define SV_FMT "%.*s"
#define SV_ARGS(s) (int)(s).count, (s).data

// ReSharper disable CppUnusedIncludeDirective
#include <stddef.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t count;
} String_View;

void sv_chop_right( String_View *, size_t );
void sv_chop_left( String_View *, size_t );
String_View StringView( char * );
char *svToString(const String_View *);
int svToBuffer(const String_View *, char *, size_t );
void sv_trim_left( String_View * );
void sv_trim_right( String_View * );
void sv_trim( String_View * );
String_View sv_chop_by_delim( String_View *, char  );
String_View sv_chop_by_type( String_View *, int (*istype)(int c) );


#endif //STRING_VIEW_H
