#import "Reading.h"
#import "OCR.h"
#import "Trackpad.h"
#import "Voice.h"
#import "Panel.h"

static OSStatus handleHotKey(EventHandlerCallRef next,EventRef event,void *ctx);
@interface TLApp:NSObject<NSApplicationDelegate,NSMenuDelegate>
@property(nonatomic,strong) NSStatusItem *status;
@property(nonatomic,strong) NSWindow *intro;
@property(nonatomic,strong) NSTextField *authState;
@property(nonatomic,strong) NSButton *authButton,*scanButton;
@property(nonatomic,strong) UKVoice *voice;
@property(nonatomic,strong) Pill *pill;
@property(nonatomic,copy) NSString *last,*detail,*route;
@property(nonatomic) double lastTap;
@property(nonatomic) NSPoint lastPoint;
@property(nonatomic) NSUInteger request;
@property(nonatomic) BOOL touchOK;
@property(nonatomic) EventHotKeyRef hot;
@property(nonatomic) EventHotKeyRef repeatHot;
@end
@implementation TLApp
- (void)watchTrackpad{
    endTap();_touchOK=NO;
    if(!pref(@"paused")){
        __weak TLApp *weakSelf=self;
        _touchOK=beginTap(^{[weakSelf handleLookup:NO];});
    }
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    _voice=[UKVoice new];_pill=[[Pill alloc]initWithDelegate:self];_voice.host=_pill.panel.contentView;
    __weak TLApp *weakSelf=self;
    _voice.onStatus=^(NSString *s,BOOL busy){
        TLApp *app=weakSelf;if(!app)return;
        app.detail=app.route?[NSString stringWithFormat:@"%@ · %@",app.route,s]:s;
        NSString *label=s;
        if(!busy&&[app.route isEqualToString:@"黄色高亮"]){
            if([s hasPrefix:@"Cambridge"])label=@"黄色高亮 · Cambridge UK";
            else if([s hasPrefix:@"系统英音"])label=@"黄色高亮 · 系统英音";
        }
        [app.pill show:app.last line:label busy:busy usable:YES];
        app.status.button.toolTip=[NSString stringWithFormat:@"%@  ·  %@",app.last,s];
    };
    _status=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    _status.button.toolTip=@"TapLingo · 三指英音";
    NSMenu *menu=[NSMenu new];menu.delegate=self;menu.autoenablesItems=NO;_status.menu=menu;
    [self updateIcon];
    EventTypeSpec eventType={kEventClassKeyboard,kEventHotKeyPressed};
    InstallApplicationEventHandler(&handleHotKey,1,&eventType,(__bridge void *)self,NULL);
    RegisterEventHotKey(kVK_ANSI_D,controlKey|optionKey,(EventHotKeyID){'TLUK',1},GetApplicationEventTarget(),0,&_hot);
    RegisterEventHotKey(kVK_ANSI_R,controlKey|optionKey,(EventHotKeyID){'TLUK',2},GetApplicationEventTarget(),0,&_repeatHot);
    [self watchTrackpad];[self menuNeedsUpdate:menu];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserver:self selector:@selector(resume:) name:NSWorkspaceDidWakeNotification object:nil];
    if(!pref(@"welcome03")||!AXIsProcessTrusted())[self help:nil];
}
- (void)resume:(NSNotification *)n{afterSec(1,^{[self watchTrackpad];});}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)flag{[self help:nil];return YES;}
- (void)applicationWillTerminate:(NSNotification *)n{
    endTap();[_voice stop];
    if(_hot)UnregisterEventHotKey(_hot);
    if(_repeatHot)UnregisterEventHotKey(_repeatHot);
}
- (void)updateIcon{
    NSImage *im=sym(pref(@"paused")?@"pause.circle":@"waveform.circle.fill",@"TapLingo",17);
    im.template=YES;_status.button.image=im;if(!im)_status.button.title=@"UK";
}
- (void)help:(id)sender {
    if(!_intro){
        _intro=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,502,388)
            styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        _intro.title=@"TapLingo  0.3   ·   三指英音";_intro.releasedWhenClosed=NO;[_intro center];
        NSView *v=_intro.contentView;
        label(v,NSMakeRect(27,337,435,18),@"T A P L I N G O     /     ENGLISH  UK",11,NSFontWeightBold,NSColor.systemTealColor);
        label(v,NSMakeRect(26,293,455,35),@"三指查词，顺便听英音",25,NSFontWeightBold,NSColor.labelColor);
        label(v,NSMakeRect(27,263,442,24),@"保留 Mac 的查询手势，朗读鼠标下的单个英文词。",14,NSFontWeightRegular,NSColor.secondaryLabelColor);
        _authState=label(v,NSMakeRect(27,216,270,24),@"",14,NSFontWeightSemibold,NSColor.labelColor);
        _authButton=actionButton(v,@"打开辅助功能设置",304,211,171,self,@selector(authorize:));
        label(v,NSMakeRect(27,187,458,23),@"1   在「隐私与安全性 → 辅助功能」里允许 TapLingo 取词。",13,NSFontWeightRegular,NSColor.labelColor);
        label(v,NSMakeRect(27,160,461,23),@"2   如遇整行总读首词，请点下方「优先读黄色高亮」。",13,NSFontWeightRegular,NSColor.labelColor);
        label(v,NSMakeRect(27,133,457,23),@"3   在 Obsidian 输入 apple garden river，依次轻点三个词。",13,NSFontWeightRegular,NSColor.labelColor);
        label(v,NSMakeRect(27,94,462,21),@"在线时用查到的单词访问剑桥词典，未能播放则读系统英音。",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
        label(v,NSMakeRect(27,73,462,21),@"局部识别需要录屏权限。小块画面只在 Mac 上处理，不会上传。",12,NSFontWeightRegular,NSColor.secondaryLabelColor);
        actionButton(v,@"试听 beautiful",19,21,150,self,@selector(demo:));
        _scanButton=actionButton(v,@"优先读黄色高亮",169,21,171,self,@selector(chooseYellow:));
        NSButton *done=actionButton(v,@"开始阅读",347,21,132,self,@selector(closeIntro:));done.keyEquivalent=@"\r";
        [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:YES block:^(NSTimer *t){if(self.intro.visible)[self authLabel];}];
    }
    [self authLabel];[NSApp activateIgnoringOtherApps:YES];[_intro makeKeyAndOrderFront:nil];
}
- (void)authLabel{
    BOOL ok=AXIsProcessTrusted();
    _authState.stringValue=ok?@"✓  已允许取词":@"需要允许辅助功能";
    _authState.textColor=ok?NSColor.systemGreenColor:NSColor.systemOrangeColor;
    BOOL priority=pref(@"ocr")&&pref(@"preferYellow");
    BOOL ready=priority&&CGPreflightScreenCaptureAccess();
    _scanButton.title=!priority?@"优先读黄色高亮":(ready?@"已优先读黄色高亮":@"允许屏幕录制");
    _scanButton.enabled=!ready;
    _authButton.title=ok?@"查看权限":@"打开辅助功能设置";
}
- (void)closeIntro:(id)sender{
    [NSUserDefaults.standardUserDefaults setBool:YES forKey:@"welcome03"];[_intro close];
}
- (void)authorize:(id)sender{
    NSDictionary *opts=@{(__bridge NSString *)kAXTrustedCheckOptionPrompt:@YES};
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)opts);
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_Accessibility"]];
}
- (void)trackpad:(id)sender{
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.Trackpad-Settings.extension"]];
}
- (void)say:(NSString *)word{
    if(!clean(word))return;
    _last=word;[_voice play:word];
}
- (void)demo:(id)sender{++_request;_route=@"试听";_pill.anchor=NSEvent.mouseLocation;[self say:@"beautiful"];}
- (void)replay:(id)sender{
    if(!_last)return;
    ++_request;_pill.anchor=NSEvent.mouseLocation;[self say:_last];
}
- (void)openEntry:(id)sender{if(_last)[NSWorkspace.sharedWorkspace openURL:entry(_last)];}
- (void)dismiss:(id)sender{++_request;[_pill hide];[_voice stop];}
- (void)problem:(NSString *)title hint:(NSString *)line{
    _detail=title;_status.button.toolTip=title;
    [_pill show:title line:line busy:NO usable:NO];
}
- (void)handleLookup:(BOOL)manual{
    if(!NSThread.isMainThread){dispatch_async(dispatch_get_main_queue(),^{[self handleLookup:manual];});return;}
    if(!manual && pref(@"paused"))return;
    NSPoint point=NSEvent.mouseLocation;
    double now=NSProcessInfo.processInfo.systemUptime;
    if(!manual && now-_lastTap<.48 && hypot(_lastPoint.x-point.x,_lastPoint.y-point.y)<15)return;
    _lastTap=now;_lastPoint=point;
    NSRunningApplication *application=NSWorkspace.sharedWorkspace.frontmostApplication;
    if(!application||application.processIdentifier==getpid())return;
    [self dismiss:nil];_pill.anchor=point;
    if(!AXIsProcessTrusted()){
        [self problem:@"请允许辅助功能" hint:@"菜单栏波形图标 → 使用与权限"];return;
    }
    NSUInteger ticket=_request;pid_t pid=application.processIdentifier;
    CGPoint pos=CGPointMake(point.x,NSMaxY(NSScreen.screens.firstObject.frame)-point.y);
    TLHost host=hostFor(application);
    BOOL priority=!manual&&pref(@"ocr")&&pref(@"preferYellow");
    // Allow the yellow overlay to appear. Keep the original tap position,
    // not the cursor position after the user has moved to another word.
    afterSec(priority?.22:0,^{
        [self readAt:pos process:pid host:host manual:manual ticket:ticket attempt:0];
    });
}
- (BOOL)active:(NSUInteger)ticket process:(pid_t)pid {
    if(ticket!=_request)return NO;
    NSRunningApplication *front=NSWorkspace.sharedWorkspace.frontmostApplication;
    return front.processIdentifier==pid||[front.bundleIdentifier.lowercaseString isEqual:@"com.apple.lookupviewservice"];
}
- (void)readAt:(CGPoint)pos process:(pid_t)pid host:(TLHost)host manual:(BOOL)manual
        ticket:(NSUInteger)ticket attempt:(NSUInteger)attempt {
    if(![self active:ticket process:pid])return;
    BOOL priority=!manual&&pref(@"ocr")&&pref(@"preferYellow");
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
            BOOL blocked=NO;
            NSString *via=nil;
            NSString *w=findWord(pos,pid,host,attempt==0,manual,priority,&blocked,&via);
            dispatch_async(dispatch_get_main_queue(),^{
                if(![self active:ticket process:pid]||blocked)return;
                if(w){self.route=via;[self say:w];return;}
                BOOL scan=pref(@"ocr"),allowed=scan&&CGPreflightScreenCaptureAccess();
                NSUInteger retries=priority?0:((allowed||host==TLNative)?1:3);
                if(attempt<retries){
                    double delay=attempt==0?.12:(attempt==1?.35:.75);
                    afterSec(delay,^{
                        [self readAt:pos process:pid host:host manual:manual ticket:ticket attempt:attempt+1];
                    });
                    return;
                }
                if(!allowed){
                    [self problem:scan?@"需允许屏幕录制":@"未定位到单词"
                             hint:scan?@"点左侧按钮查看权限":@"点左侧开启高亮取词，或按 ⌃⌥D"];
                    [self.pill offerScan];return;
                }
                if(!AXIsProcessTrusted())return;
                ocrAt(pos,^(NSString *result,TLOCRStatus status){
                    if(![self active:ticket process:pid]||!pref(@"ocr")||!AXIsProcessTrusted())return;
                    if(result){
                        self.route=status==TLHighlighted?@"黄色高亮":@"局部识别";
                        [self say:result];return;
                    }
                    if(status==TLCaptureFailed){
                        [self problem:@"无法读取局部画面" hint:@"点左侧查看录屏权限，授权后重开"];
                        [self.pill offerScan];
                    }else if(status==TLRecognitionFailed){
                        [self problem:@"本机文字识别失败" hint:@"选中单词再按 ⌃⌥D"];
                    }else [self problem:@"指针附近未识别到单词" hint:@"指向单词中间或选中后按 ⌃⌥D"];
                });
            });
        }
    });
}
- (void)switchPaused:(id)sender{flip(@"paused");[self dismiss:nil];[self updateIcon];[self watchTrackpad];}
- (void)switchLocal:(id)sender{flip(@"local");[self dismiss:nil];}
- (void)switchWait:(id)sender{flip(@"patient");}
- (void)switchPanel:(id)sender{flip(@"quietPanel");[_pill hide];}
- (void)screenSettings:(id)sender{
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"]];
}
- (void)requestScan:(BOOL)priority {
    [self dismiss:nil];
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert *alert=[NSAlert new];
    alert.messageText=priority?@"三指轻点时优先读黄色高亮？":@"开启局部文字识别？";
    NSString *purpose=priority?
        @"每次三指查词时，TapLingo 先查找指针下的黄色高亮，只读框里的词。找不到黄色时，按指针位置识别。":
        @"仅在页面无法返回可靠位置时，TapLingo 才会识别指针附近的单词。";
    alert.informativeText=[purpose stringByAppendingString:
        @"\n\n需要屏幕录制权限。只读取最多 480 × 82 点的小块画面。画面仅在本机处理，不保存、不上传。在线模式会把识别出的单词发给剑桥。"];
    [alert addButtonWithTitle:priority?@"优先读黄色高亮":@"开启局部识别"];[alert addButtonWithTitle:@"取消"];
    if([alert runModal]!=NSAlertFirstButtonReturn)return;
    [NSUserDefaults.standardUserDefaults setBool:YES forKey:@"ocr"];
    [NSUserDefaults.standardUserDefaults setBool:priority forKey:@"preferYellow"];
    if(!CGPreflightScreenCaptureAccess()&&!CGRequestScreenCaptureAccess())[self screenSettings:nil];
    [self authLabel];
}
- (void)chooseYellow:(id)sender{
    if(pref(@"ocr")&&pref(@"preferYellow")){[self screenSettings:nil];return;}
    [self requestScan:YES];
}
- (void)enableScan:(id)sender{
    [_pill hide];
    if(pref(@"ocr")){[self screenSettings:nil];return;}
    [self chooseYellow:nil];
}
- (void)switchYellow:(id)sender{
    if(pref(@"ocr")&&pref(@"preferYellow")){
        [self dismiss:nil];flip(@"preferYellow");[self authLabel];return;
    }
    [self chooseYellow:sender];
}
- (void)switchOCR:(id)sender{
    if(pref(@"ocr")){
        [self dismiss:nil];
        [NSUserDefaults.standardUserDefaults setBool:NO forKey:@"preferYellow"];
        flip(@"ocr");[self authLabel];return;
    }
    [self requestScan:NO];
}
- (void)menuNeedsUpdate:(NSMenu *)m {
    [m removeAllItems];
    void(^item)(NSString *,SEL,BOOL)=^(NSString *s,SEL act,BOOL checked){
        NSMenuItem *it=[m addItemWithTitle:s action:act keyEquivalent:@""];
        it.target=self;it.enabled=act!=NULL;it.state=checked?NSControlStateValueOn:NSControlStateValueOff;
    };
    item(@"TapLingo  0.3   /   UK",NULL,NO);
    if(_detail)item(_detail,NULL,NO);
    if(!AXIsProcessTrusted())item(@"允许辅助功能…",@selector(authorize:),NO);
    item(@"三指自动朗读",@selector(switchPaused:),!pref(@"paused"));
    item(@"显示重播浮窗",@selector(switchPanel:),!pref(@"quietPanel"));
    if(_last) {
        [m addItem:NSMenuItem.separatorItem];
        item([NSString stringWithFormat:@"再听一次  %@%@",_last,_repeatHot?@"    ⌃⌥R":@""],@selector(replay:),NO);
        item(@"在剑桥词典查看",@selector(openEntry:),NO);
        item(@"停止播放",@selector(dismiss:),NO);
    }
    [m addItem:NSMenuItem.separatorItem];
    item(@"仅用系统英音 · 离线",@selector(switchLocal:),pref(@"local"));
    if(!pref(@"local"))item(@"延长剑桥等待至 7 秒",@selector(switchWait:),pref(@"patient"));
    if(!_touchOK&&!pref(@"paused"))item(@"触控板不可用，请用 ⌃⌥D",NULL,NO);
    item(@"优先读黄色高亮",@selector(switchYellow:),pref(@"ocr")&&pref(@"preferYellow"));
    item(@"允许局部识别（OCR）",@selector(switchOCR:),pref(@"ocr"));
    if(pref(@"ocr")&&!CGPreflightScreenCaptureAccess())item(@"局部识别等待录屏权限",@selector(screenSettings:),NO);
    [m addItem:NSMenuItem.separatorItem];
    item(_hot?@"选词或指向单词后按  ⌃⌥D":@"取词快捷键被占用",NULL,NO);
    item(@"试听 beautiful",@selector(demo:),NO);
    item(@"三指手势设置…",@selector(trackpad:),NO);
    item(@"使用与权限…",@selector(help:),NO);
    NSMenuItem *exit=[m addItemWithTitle:@"退出 TapLingo" action:@selector(terminate:) keyEquivalent:@"q"];exit.target=NSApp;
}
@end
static OSStatus handleHotKey(EventHandlerCallRef next,EventRef event,void *ctx){
    EventHotKeyID iden;
    if(GetEventParameter(event,kEventParamDirectObject,typeEventHotKeyID,NULL,sizeof iden,NULL,&iden)!=noErr||iden.signature!='TLUK')return eventNotHandledErr;
    TLApp *app=(__bridge TLApp *)ctx;
    if(iden.id==1)[app handleLookup:YES];else if(iden.id==2)[app replay:nil];
    return noErr;
}
int main(int argc,const char **argv){
    @autoreleasepool {
        if(argc>1 && !strcmp(argv[1],"--check")){
            if(![extract(@"This is a thyroid, gland.",12) isEqual:@"thyroid"] || clean(@"two words") || ![clean(@"“Beautiful”") isEqual:@"Beautiful"])return 1;
            if(![NSBundle.mainBundle URLForResource:@"UKPlayer" withExtension:@"js"])return 2;
            if(!isCambridge(entry(@"thyroid")) || isCambridge([NSURL URLWithString:@"https://example.com"]))return 3;
            if(!tlSelection(true,(TLBox){0},1,1,false)||tlSelection(false,(TLBox){0},1,1,false))return 4;
            if(![extract(@"The thyroid gland.",6) isEqual:@"thyroid"]||![clean(@"beautiful\n") isEqual:@"beautiful"])return 5;
            TLBox line={20,10,166,20},failed[]={line,line,line};
            TLBox words[]={{20,10,40,20},{67,10,57,20},{133,10,53,20}};
            if(tlChoose(failed,3,90,19)!=-1||tlChoose(words,3,90,19)!=1||
               tlChoose(words,3,160,19)!=2||tlChoose(words,3,33,19)!=0)return 6;
            puts("TapLingo 0.3 self-check OK");return 0;
        }
        NSApplication *a=[NSApplication sharedApplication];
        [a setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) TLApp *delegate=[TLApp new];a.delegate=delegate;
        [a run];(void)delegate;
    }return 0;
}
