#include "feed.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr,"line %d: %s\n",__LINE__,#expr); exit(1); } } while (0)

static Result word(const char *hex) {
    Result r={0};
    r.length=(unsigned)strlen(hex)/2;
    for (unsigned i=0; i<r.length; i++)
        CHECK(sscanf(hex+2*i,"%2hhx",r.word+i)==1);
    return r;
}

int main(void) {
    char out[64];
    Result df17=word("8d4baa7923508674103820b6ad06");
    CHECK(feed_eligible(&df17));
    CHECK(feed_format_avr(&df17,out,sizeof(out))==31);
    CHECK(!strcmp(out,"*8D4BAA7923508674103820B6AD06;\n"));

    Result df11=word("5d4840de2f3d1a");
    CHECK(feed_eligible(&df11));
    CHECK(feed_format_avr(&df11,out,sizeof(out))==17);
    CHECK(!strcmp(out,"*5D4840DE2F3D1A;\n"));

    CHECK(feed_format_avr(&df17,out,30)==0);
    Result test=word("20c0ffd7ee5fbe");
    test.length=14;
    CHECK(!feed_eligible(&test));
    df17.evidence_index=1;
    CHECK(!feed_eligible(&df17));
    df17.evidence_index=0;
    df17.length=0;
    CHECK(!feed_eligible(&df17));
    CHECK(feed_format_avr(NULL,out,sizeof(out))==0);
    return 0;
}
