#include <stdio.h>
#include <assert.h>
#include "Core.h"

static int tests=0;
static void checkWord(const char *text, size_t pos, const char *want) {
    uint16_t units[256];
    size_t n=strlen(text);
    assert(n<256);
    for(size_t i=0;i<n;i++)units[i]=(unsigned char)text[i];
    TLSpan s=wordAt(units,n,pos);
    assert(s.length==strlen(want) && memcmp(text+s.start,want,s.length)==0);
    tests++;
}
static void checkTap(int fingers, double duration, float dx, float dy, bool expect){
    Tap t={0};
    assert(!advanceTap(&t,1,10.0,0.4,0.5));
    assert(!advanceTap(&t,fingers,10.009,0.4,0.5));
    assert(!advanceTap(&t,fingers,10+duration-0.004,0.4+dx,0.5+dy));
    assert(advanceTap(&t,0,10+duration,0,0)==expect);
    assert(!advanceTap(&t,0,10+duration+0.001,0,0));
    tests++;
}
int main(void){
    checkWord("a thyroid, gland.",2,"thyroid");
    checkWord("a thyroid, gland.",8,"thyroid");
    checkWord("a thyroid, gland.",9,"");
    checkWord("well-being",4,"well-being");
    checkWord("don't",3,"don't");
    checkWord("it's easy.",8,"easy");
    checkWord("gland",5,"");
    checkWord("ID42",0,"");
    checkWord("email@example.com",1,"");
    checkWord("email@example.com",7,"");
    checkWord("person_name",9,"");
    checkWord("https://host",9,"");
    checkWord("worked",0,"worked");
    checkWord("123",0,"");
    checkWord("ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZabcd",4,"");
    checkWord("",0,"");
    uint16_t mixed[]={0x7532,'d','o','n',0x2019,'t',0x3002};
    TLSpan r=wordAt(mixed,7,3);assert(r.start==1&&r.length==5);tests++;
    checkTap(3,0.115,0.001,-0.003,true);
    checkTap(2,0.110,0.001,-0.002,false);
    checkTap(4,0.119,0,0,false);
    checkTap(1,0.140,0,0,false);
    checkTap(3,0.150,0,0.11,false);
    checkTap(3,0.155,-0.14,0,false);
    checkTap(3,0.37,0,0,false);
    checkTap(3,0.013,0,0,false);
    Tap t={0};
    advanceTap(&t,3,10.0,0.4,0.5);
    advanceTap(&t,4,10.03,0.4,0.5);
    advanceTap(&t,3,10.06,0.4,0.5);
    assert(!advanceTap(&t,0,10.1,0,0));tests++;
    advanceTap(&t,3,10.2,0.44,0.55);
    advanceTap(&t,2,10.26,0.66,0.55);
    assert(advanceTap(&t,0,10.3,0,0));tests++;
    advanceTap(&t,3,10.5,0.4,0.5);
    assert(!advanceTap(&t,0,11.5,0,0));tests++;
    printf("Core: %d cases passed\n",tests);
    return 0;
}
