// SPDX-License-Identifier: MIT
/* Kyle Dickson (@KyleDicksonx)
 *
 * Based on the code displayed in this video https://www.youtube.com/watch?v=y8PLpDgZc0E
 *
 * The String_View struct is designed to ease string manipulation in C.
 * The functions that operate on the String_View struct are designed
 * to make it simple to make changes to the contained string.
 *
 */

#include "../includes/StringViews.h"

/**
 * Removes n characters from the right of the string by decrementing
 * the associated length counter.
 * @param sv A pointer to a String_View struct
 * @param n The number of characters to chop from the right of the string
 */
void sv_chop_right( String_View *sv, size_t n ) {
    if ( n > sv->count ) n = sv->count;
    sv->count -= n;
}

/**
 * Removes n characters from the left of the string by incrementing
 * the string pointer.
 * @param sv A pointer to a String_View struct
 * @param n The number of characters to chop from the left of the string
 */
void sv_chop_left( String_View *sv, size_t n ) {
    if ( n > sv->count ) n = sv->count;
    sv->count -= n;
    sv->data += n;
}

/**
 * Basically a constructor for a String_View.
 * @param cString  A null terminated array of characters.
 * @return A String_View struct containing the given string
 */
String_View StringView( char *cString ) {
    return (String_View) {
        .data = cString,
        .count = strlen( cString )
    };
}

/**
 * Allocates a new string and copies the String_View's data to it
 * up to .count chars. Then returns the pointer to the allocated memory.
 * It is up to the caller to free the allocated memory.
 * @param sv A pointer to a String_View struct
 * @return A pointer to a null terminated string that was dynamically allocated
 */
char *svToString( const String_View *sv ) {
    char *s = malloc( sv->count + 1 );
    if ( s == NULL ) return NULL;
    memcpy( s, sv->data, sv->count );
    s[sv->count] = 0; //null terminator
    return s;
}

/**
 * Circumvents the need to allocate new memory for the string by
 * getting a predefined buffer from the user. Takes the data from
 * the string view and copies it to the given buffer. It
 * copies .count number of characters to the result.
 * @param sv A pointer to a String_View struct
 * @param result The place where the result string will be stored
 * @param size
 * @return 0 on success
 *         1 if the given result pointer was null
 *         2 if the given size is less than the size of the string to be written into it
 */
int svToBuffer( const String_View *sv, char *result, const size_t size ) {
    if ( result == NULL) return 1;
    if ( size < sv->count + 1 ) return 2;
    memcpy( result, sv->data, sv->count );
    result[sv->count] = 0; //null terminator
    return 0;
}

/**
 * Trims whitespace characters from the left hand side of the string.
 * Whitespace characters are the characters determined by isspace from
 * ctype.h to be spaces. Those characters are the following:
 * ' ', '\n', '\t', '\n', '\v', '\f', '\r'
 * @param sv A pointer to a String_View struct
 */
void sv_trim_left( String_View *sv ) {
    while ( sv->count > 0 && isspace( (unsigned char) sv->data[0] ) ) {
        sv_chop_left( sv, 1 );
    }
}

/**
 * Trims whitespace characters from the right hand side of the string.
 * Whitespace characters are the characters determined by isspace from
 * ctype.h to be spaces. Those characters are the following:
 * ' ', '\n', '\t', '\n', '\v', '\f', '\r'
 * @param sv A pointer to a String_View struct
 */
void sv_trim_right( String_View *sv ) {
    while ( sv->count > 0 && isspace( (unsigned char) sv->data[sv->count - 1] ) ) {
        sv_chop_right( sv, 1 );
    }
}

/**
 * Trims whitespace characters from the left and right hand side of the string.
 * Whitespace characters are the characters determined by isspace from
 * ctype.h to be spaces. Those characters are the following:
 * ' ', '\n', '\t', '\n', '\v', '\f', '\r'
 * @param sv A pointer to a String_View struct
 */
void sv_trim( String_View *sv ) {
    sv_trim_left( sv );
    sv_trim_right( sv );
}

/**
 * Split the given string into 2 based on the given delimiter.
 * Only the first instance of the delimiter will split the string.
 * All remaining characters matching the delimiter will remain in the post-delimiter String_View
 * @param post A pointer to a String_View struct.
 *             It will contain the remaindering string post-delimiter after the function.
 * @param delimiter The character that will split the string.
 * @return A String_View struct with the string pre-delimiter.
 */
String_View sv_chop_by_delim( String_View *post, const char delimiter ) {
    size_t i = 0;
    while ( i < post->count && post->data[i] != delimiter ) {
        i++;
    }
    const String_View pre = { .data = post->data, .count = i };
    sv_chop_left( post, i < post->count ? i + 1 : i ); //remove split half + delim
    return pre;
}


/**
 * Split the given string into 2 based on the given delimiter class.
 * The function istype is used to determine if a character is of a specific type.
 * Examples of such functions are isspace, isalnum, and isupper from ctype.h.
 * See ctype.h for a full list of available functions.
 * Only the first instance of a character matching the delimiter class will split the string.
 * All remaining characters matching the delimiter class will remain in the post-delimiter String_View
 * @param post A pointer to a String_View struct.
 *             It will contain the remaindering string post-delimiter after the function.
 * @param istype A function pointer that expects an int argument and returns an int.
 * @return A String_View struct with the string pre-delimiter.
 */
String_View sv_chop_by_type( String_View *post, int (*istype)(int c) ) {
    size_t i = 0;
    while ( i < post->count && !istype( (unsigned char) post->data[i] ) ) {
        i++;
    }
    const String_View pre = { .data = post->data, .count = i };
    sv_chop_left( post, i < post->count ? i + 1 : i ); //remove split half + delim
    return pre;
}

