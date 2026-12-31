static NSColor *rgb(int c){return [NSColor colorWithSRGBRed:((c>>16)&255)/255.0 green:((c>>8)&255)/255.0 blue:(c&255)/255.0 alpha:1];}
static NSImage *sym(NSString *symbol,NSString *desc,CGFloat size){
    NSImage *img=[NSImage imageWithSystemSymbolName:symbol accessibilityDescription:desc];
    return [img imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:size weight:NSFontWeightMedium]];
}
@interface ClickButton:NSButton @end
@implementation ClickButton
- (BOOL)acceptsFirstMouse:(NSEvent *)e{return YES;}
@end
static NSTextField *label(NSView *parent,NSRect frame,NSString *title,CGFloat size,CGFloat weight,NSColor *tint){
    NSTextField *t=[NSTextField labelWithString:title];t.frame=frame;t.font=[NSFont systemFontOfSize:size weight:weight];
    t.textColor=tint;t.lineBreakMode=NSLineBreakByTruncatingTail;t.selectable=NO;
    [parent addSubview:t];return t;
}
static NSButton *smallButton(NSView *p,NSRect frame,NSString *glyph,NSString *tip,id target,SEL action,BOOL primary){
    ClickButton *b=[[ClickButton alloc]initWithFrame:frame];b.bordered=NO;b.title=@"";
    b.image=sym(glyph,tip,primary?18:14);b.imagePosition=NSImageOnly;b.toolTip=tip;
    b.target=target;b.action=action;b.contentTintColor=primary?rgb(0x092735):rgb(0xe5eff4);
    if(primary){b.wantsLayer=YES;b.layer.cornerRadius=frame.size.width/2;b.layer.backgroundColor=rgb(0x87e4d7).CGColor;}
    [b setAccessibilityLabel:tip];[p addSubview:b];return b;
}
@interface Pill:NSObject
@property(nonatomic,strong) NSPanel *panel;
@property(nonatomic,strong) NSTextField *title,*sub;
@property(nonatomic,strong) NSButton *again,*link;
@property(nonatomic,strong) NSButton *scan;
@property(nonatomic) NSUInteger token;
@property(nonatomic) NSPoint anchor;
@end
@implementation Pill
- (id)initWithDelegate:(id)owner {
    if((self=[super init])){
        _panel=[[NSPanel alloc]initWithContentRect:NSMakeRect(0,0,348,68)
           styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
        _panel.opaque=NO;_panel.backgroundColor=NSColor.clearColor;_panel.hasShadow=YES;
        _panel.floatingPanel=YES;_panel.hidesOnDeactivate=NO;_panel.level=NSPopUpMenuWindowLevel;
        _panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorIgnoresCycle;
        _panel.movableByWindowBackground=YES;_panel.releasedWhenClosed=NO;
        NSView *v=_panel.contentView;v.wantsLayer=YES;v.layer.cornerRadius=19;
        v.layer.masksToBounds=YES;v.layer.backgroundColor=[rgb(0x132636) colorWithAlphaComponent:0.98].CGColor;
        v.layer.borderColor=[NSColor colorWithWhite:1 alpha:.13].CGColor;v.layer.borderWidth=1;
        _again=smallButton(v,NSMakeRect(13,13,42,42),@"speaker.wave.2.fill",@"重播读音",owner,@selector(replay:),YES);
        _scan=smallButton(v,NSMakeRect(13,13,42,42),@"text.viewfinder",@"开启局部识别或查看权限",owner,@selector(enableScan:),YES);
        _scan.hidden=YES;
        _title=label(v,NSMakeRect(68,32,193,25),@"TapLingo",18,NSFontWeightSemibold,NSColor.whiteColor);
        _sub=label(v,NSMakeRect(68,11,203,18),@"英国英语",11.5,NSFontWeightMedium,rgb(0xaad8d9));
        _link=smallButton(v,NSMakeRect(270,17,32,34),@"book",@"打开剑桥词条",owner,@selector(openEntry:),NO);
        smallButton(v,NSMakeRect(306,17,30,34),@"xmark",@"停止并关闭",owner,@selector(dismiss:),NO);
    }return self;
}
- (void)hide{++_token;[_panel orderOut:nil];}
- (void)offerScan {
    _again.hidden=YES;_scan.hidden=NO;_link.hidden=YES;
    NSUInteger t=++_token;
    afterSec(10,^{if(self.token==t)[self hide];});
}
- (void)show:(NSString *)word line:(NSString *)line busy:(BOOL)busy usable:(BOOL)usable {
    _again.hidden=NO;_scan.hidden=YES;_link.hidden=!usable;
    _title.stringValue=word;_title.toolTip=word;_sub.stringValue=line;_sub.toolTip=line;
    _again.enabled=usable;_link.enabled=usable;_again.image=sym(busy?@"waveform":@"speaker.wave.2.fill",@"重播",18);
    NSUInteger t=++_token;
    if(pref(@"quietPanel")&&usable){[_panel orderOut:nil];return;}
    NSScreen *screen=NSScreen.mainScreen;
    for(NSScreen *s in NSScreen.screens)if(NSPointInRect(_anchor,s.frame)){screen=s;break;}
    NSRect f=screen.visibleFrame;
    CGFloat x=round(NSMidX(f)-174),y=NSMinY(f)+34;
    if(_anchor.y<y+90)y=NSMaxY(f)-108;
    [_panel setFrameOrigin:NSMakePoint(x,y)];[_panel orderFrontRegardless];
    if(!busy)afterSec(4.8,^{if(self.token==t)[self hide];});
}
@end
static NSButton *actionButton(NSView *host,NSString *name,CGFloat x,CGFloat y,CGFloat width,id owner,SEL action){
    NSButton *b=[NSButton buttonWithTitle:name target:owner action:action];b.bezelStyle=NSBezelStyleRounded;
    b.frame=NSMakeRect(x,y,width,34);[host addSubview:b];return b;
}
