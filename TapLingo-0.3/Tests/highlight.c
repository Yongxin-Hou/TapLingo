#include <assert.h>
#include <stdio.h>
#include "Highlight.h"
static uint8_t canvas[2*480*2*82*4];
static void fill(int scale,int x,int y,int w,int h,int yellow){
    for(int j=scale*y;j<scale*(y+h);j++)
        for(int i=scale*x;i<scale*(x+w);i++){
            uint8_t *q=canvas+4*(j*scale*480+i);
            q[0]=yellow?248:20;q[1]=yellow?235:19;q[2]=yellow?32:30;
        }
}
int main(int argc,char **argv){
    if(argc==6){
        int w=atoi(argv[1]),h=atoi(argv[2]),x=atoi(argv[3]),y=atoi(argv[4]),s=atoi(argv[5]);
        assert(w>0&&h>0&&w<=960&&h<=164&&fread(canvas,4,w*h,stdin)==(size_t)w*h);
        TLHighlight rect=tlDetect(canvas,w,h,x,y,s);
        fprintf(stderr,"highlight %d %d %d %d\n",rect.x,rect.y,rect.w,rect.h);
        int a=0,b=0;uint8_t *pgm=tlIsolate(canvas,w,h,rect,&a,&b);
        if(!pgm)return 2;
        printf("P5\n%d %d\n255\n",a,b);fwrite(pgm,1,(size_t)a*b,stdout);
        free(pgm);return 0;
    }
    int n=0;
    for(int scale=1;scale<=2;scale++){
        int W=480*scale,H=82*scale;
        memset(canvas,255,sizeof canvas);
        // Text groups with different lengths; there is a stray yellow marker on another row.
        int starts[]={48,125,269,390},widths[]={64,125,105,48};
        for(int i=0;i<4;i++){
            fill(scale,starts[i],31,widths[i],23,1);
            fill(scale,starts[i]+2,35,widths[i]-4,3,0);
        }
        fill(scale,110,4,195,20,1);
        for(int i=0;i<4;i++){
            for(int edge=0;edge<3;edge++){
                int x=starts[i]+1+edge*(widths[i]-2)/2;
                TLHighlight box=tlDetect(canvas,W,H,x*scale,37*scale,scale);
                assert(box.x==starts[i]*scale&&box.w==widths[i]*scale&&box.y==31*scale);
                int w=0,h=0;uint8_t *out=tlIsolate(canvas,W,H,box,&w,&h);
                assert(out&&w>box.w&&h>box.h&&out[0]==255);free(out);n++;
            }
        }
        assert(!tlDetect(canvas,W,H,255*scale,41*scale,scale).w);n++;
        assert(!tlDetect(canvas,W,H,65*scale,66*scale,scale).w);n++;
        memset(canvas,255,sizeof canvas);
        assert(!tlDetect(canvas,W,H,100*scale,42*scale,scale).w);n++;
        fill(scale,0,30,60,21,1);
        assert(!tlDetect(canvas,W,H,20*scale,38*scale,scale).w);n++;
    }
    printf("Highlight segmentation: %d cases passed\n",n);
}
