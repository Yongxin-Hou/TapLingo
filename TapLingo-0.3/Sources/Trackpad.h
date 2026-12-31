// Passively recognise three-finger taps, leaving native Look Up untouched.
// The private driver is optional. Hotkeys do not depend on it.
typedef void (*MTFrame)(void *,Touch *,size_t,double,size_t);
static void *driver,*device;
static void (*unregTap)(void *,MTFrame),(*registerTap)(void *,MTFrame);
static int (*stopTap)(void *),(*startTap)(void *,int);
static void (*releaseTap)(void *);
static void *(*createTap)(void);
static void (^tapAction)(void);
static Tap tapState;
static void touchFrame(void *d,Touch *touches,size_t n,double stamp,size_t frame){
    if(n>24||(!touches&&n))return;
    int count=0;float x=0,y=0;
    for(size_t i=0;i<n;i++){
        if(touches[i].state==3||touches[i].state==4){++count;x+=touches[i].x;y+=touches[i].y;}
    }
    if(count){x/=count;y/=count;}
    if(advanceTap(&tapState,count,stamp,x,y))
        dispatch_async(dispatch_get_main_queue(),^{if(tapAction)tapAction();});
}
static void endTap(void){
    tapAction=nil;
    if(device){stopTap(device);unregTap(device,touchFrame);releaseTap(device);device=NULL;}
}
static BOOL beginTap(void (^cb)(void)){
    endTap();
    if(!driver)driver=dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport",RTLD_LAZY|RTLD_LOCAL);
    if(!driver)return NO;
    createTap=dlsym(driver,"MTDeviceCreateDefault");
    registerTap=dlsym(driver,"MTRegisterContactFrameCallback");
    unregTap=dlsym(driver,"MTUnregisterContactFrameCallback");
    startTap=dlsym(driver,"MTDeviceStart");stopTap=dlsym(driver,"MTDeviceStop");
    releaseTap=dlsym(driver,"MTDeviceRelease");
    if(!createTap||!startTap||!stopTap||!registerTap||!unregTap||!releaseTap)return NO;
    device=createTap();if(!device)return NO;
    tapState=(Tap){0};tapAction=[cb copy];registerTap(device,touchFrame);
    if(startTap(device,0)!=0){endTap();return NO;}
    return YES;
}
static void afterSec(double seconds,dispatch_block_t block){
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,(int64_t)(seconds*NSEC_PER_SEC)),dispatch_get_main_queue(),block);
}
static BOOL pref(NSString *key){return [NSUserDefaults.standardUserDefaults boolForKey:key];}
static void flip(NSString *key){[NSUserDefaults.standardUserDefaults setBool:!pref(key) forKey:key];}
static BOOL isCambridge(NSURL *url){
    return [url.scheme.lowercaseString isEqual:@"https"]&&[url.host.lowercaseString isEqual:@"dictionary.cambridge.org"]&&
        !url.user&&!url.password&&(!url.port||url.port.integerValue==443);
}
