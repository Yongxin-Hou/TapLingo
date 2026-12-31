#include <stdio.h>
#include <assert.h>
#include "Target.h"
int main(void){
    // Synthetic screen coordinates. A selected word, page heading and a
    // dictionary popover are stacked above/below the pointer.
    const TLBox row={632,157,480,42};
    const TLBox word=tlFromVision(row,(TLBox){202./480,8./42,77./480,25./42});
    const TLBox heading={835,124,97,23},pop={702,251,95,26},none={0};
    assert(fabs(word.x-834)<1e-8);
    assert(fabs(word.y-166)<1e-8);
    assert(isfinite(tlDistance(word,872,178)));
    assert(isinf(tlDistance(heading,872,178)));
    assert(isinf(tlDistance(pop,872,178)));
    assert(isinf(tlDistance(none,0,0)));
    assert(tlSelection(true,none,0,0,false));
    assert(tlSelection(false,none,0,0,true));
    assert(!tlSelection(false,none,0,0,false));
    assert(!tlSelection(false,heading,872,178,true));
    assert(tlSelection(false,word,872,178,false));
    assert(tlSelection(true,heading,872,178,false));
    const TLBox left=tlFromVision((TLBox){-520,-240,480,82},(TLBox){.4,.4,.15,.2});
    assert(tlHit(left,-285,-200,1,2));
    assert(!tlHit(left,285,200,1,2));
    assert(!tlUsable((TLBox){NAN,0,30,40}));
    assert(tlDistance(word,870,178)<tlDistance((TLBox){873,170,45,16},870,178));
    TLBox fields[]={{20,10,40,20},{67,10,57,20},{133,10,53,20}};
    TLBox whole={20,10,166,20},bogus[]={whole,whole,whole};
    TLBox shuffled[]={fields[2],fields[0],fields[1]};
    int cases=16;
    for(int i=0;i<3;i++){
        TLBox f=fields[i];
        for(int j=0;j<3;j++){
            double x=f.x+2+j*(f.w-4)*.5;
            TLBox glyph={x-2,10,7,20};
            assert(tlChoose(fields,3,x,20)==i);cases++;
            assert(tlChoose(shuffled,3,x,20)==(i+1)%3);cases++;
            assert(tlChoose(bogus,3,x,20)==-1);cases++;
            assert(tlVerifiedRange(f,glyph,fields[(i+1)%3],6,x,20));cases++;
            assert(!tlVerifiedRange(whole,whole,whole,6,x,20));cases++;
            assert(!tlVerifiedRange(whole,none,none,6,x,20));cases++;
        }
    }
    assert(!tlVerifiedRange(fields[0],(TLBox){20,10,8,20},fields[1],5,82,20));cases++;
    assert(!tlVerifiedRange(fields[1],fields[1],fields[2],6,82,20));cases++;
    assert(tlChoose(fields,3,100,49)==-1);cases++;
    assert(tlChoose(fields,3,128.5,17)==-1);cases++;
    assert(tlChoose(fields,0,33,17)==-1);cases++;
    assert(!tlVerifiedRange(fields[0],none,none,5,34,20));cases++;
    printf("Target geometry and selection: %d checks passed\n",cases);
}
