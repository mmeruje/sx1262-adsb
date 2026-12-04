/* Feed only the frames an ADS-B receiver can use. The decoder has already
 * checked the Mode S CRC; this layer keeps supporting traces and the bench
 * TEST word off the wire. */
#include "feed.h"

static char hex_digit(unsigned value) {
    return value<10 ? (char)('0'+value) : (char)('A'+value-10);
}

bool feed_eligible(const Result *result) {
    if (!result || !result->length || result->evidence_index) return false;
    unsigned df=result->word[0]>>3;
    return (df==11 && result->length==7) || (df==17 && result->length==14);
}

size_t feed_format_avr(const Result *result, char *out, size_t capacity) {
    if (!out || !feed_eligible(result)) return 0;
    size_t need=2*(size_t)result->length+4; /* '*', hex, ';', '\n', NUL */
    if (capacity<need) return 0;
    size_t used=0;
    out[used++]='*';
    for (unsigned i=0; i<result->length; i++) {
        out[used++]=hex_digit(result->word[i]>>4);
        out[used++]=hex_digit(result->word[i]&15);
    }
    out[used++]=';';
    out[used++]='\n';
    out[used]=0;
    return used;
}
