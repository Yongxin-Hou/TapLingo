@interface UKVoice : NSObject<WKNavigationDelegate,WKScriptMessageHandler>
@property(nonatomic,strong) WKWebView *web;
@property(nonatomic,strong) AVSpeechSynthesizer *synth;
@property(nonatomic,copy) NSString *word,*script;
@property(nonatomic,copy) void (^onStatus)(NSString *label,BOOL busy);
@property(nonatomic,weak) NSView *host;
@property(nonatomic) NSUInteger generation;
@property(nonatomic) BOOL playing,ready;
@end
@implementation UKVoice
- (id)init {
    if((self=[super init])){
        _synth=[AVSpeechSynthesizer new];
        NSURL *file=[NSBundle.mainBundle URLForResource:@"UKPlayer" withExtension:@"js"];
        if(file)_script=[NSString stringWithContentsOfURL:file encoding:NSUTF8StringEncoding error:nil];
    }return self;
}
- (void)discardWeb {
    WKWebView *w=_web;_web=nil;_ready=NO;_playing=NO;
    if(!w)return;
    [w.configuration.userContentController removeScriptMessageHandlerForName:@"tapVoice" contentWorld:WKContentWorld.defaultClientWorld];
    w.navigationDelegate=nil;
    [w pauseAllMediaPlaybackWithCompletionHandler:nil];
    [w stopLoading];[w removeFromSuperview];
}
- (void)stop {
    ++_generation;[self discardWeb];
    [_synth stopSpeakingAtBoundary:AVSpeechBoundaryImmediate];
}
- (void)local:(NSString *)reason {
    [self discardWeb];++_generation;
    AVSpeechSynthesisVoice *voice=nil;
    for(AVSpeechSynthesisVoice *v in AVSpeechSynthesisVoice.speechVoices){
        if([v.language isEqual:@"en-GB"]&&[v.name localizedCaseInsensitiveContainsString:@"Daniel"]&&
            (!voice||v.quality>voice.quality))voice=v;
    }
    if(!voice)voice=[AVSpeechSynthesisVoice voiceWithLanguage:@"en-GB"];
    if(!voice||![voice.language isEqualToString:@"en-GB"]){self.onStatus(@"请下载系统英国英语语音",NO);return;}
    AVSpeechUtterance *u=[AVSpeechUtterance speechUtteranceWithString:_word];
    u.voice=voice;u.rate=0.45f;
    [_synth speakUtterance:u];
    self.onStatus([NSString stringWithFormat:@"系统英音 · %@ · %@",voice.name,reason],NO);
}
- (void)armTimeout {
    NSUInteger g=_generation;
    afterSec(pref(@"patient")?7.0:3.6,^{
        if(g==self.generation&&self.web&&!self.ready)[self local:@"等待超时"];
    });
}
- (void)play:(NSString *)word {
    BOOL replay=_web&&_ready&&[_word isEqualToString:word]&&!pref(@"local");
    _word=word;
    if(replay){
        _generation++;_ready=NO;self.onStatus(@"剑桥英音 · 重播中",YES);[self armTimeout];
        NSUInteger g=_generation;
        [_web evaluateJavaScript:@"window.tapLingoReplay()" inFrame:nil inContentWorld:WKContentWorld.defaultClientWorld completionHandler:^(id result,NSError *err){
            if(err&&g==self.generation)[self local:@"重播备用"];
        }];return;
    }
    [self stop];
    if(pref(@"local")){[self local:@"离线模式"];return;}
    if(!_script.length){[self local:@"缺少播放器"];return;}
    self.onStatus(@"正在连接剑桥词典…",YES);
    NSString *literal=[[NSString alloc] initWithData:[NSJSONSerialization dataWithJSONObject:word options:NSJSONWritingFragmentsAllowed error:nil] encoding:NSUTF8StringEncoding];
    NSString *js=[_script stringByReplacingOccurrencesOfString:@"__EXPECTED_WORD__" withString:literal];
    WKUserContentController *content=[WKUserContentController new];
    [content addScriptMessageHandler:self contentWorld:WKContentWorld.defaultClientWorld name:@"tapVoice"];
    [content addUserScript:[[WKUserScript alloc]initWithSource:js injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES inContentWorld:WKContentWorld.defaultClientWorld]];
    WKWebViewConfiguration *cfg=[WKWebViewConfiguration new];cfg.userContentController=content;
    cfg.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
    cfg.mediaTypesRequiringUserActionForPlayback=WKAudiovisualMediaTypeNone;
    cfg.defaultWebpagePreferences.allowsContentJavaScript=NO;
    _web=[[WKWebView alloc]initWithFrame:NSMakeRect(0,0,1,1) configuration:cfg];_web.navigationDelegate=self;
    if(self.host)[self.host addSubview:_web positioned:NSWindowBelow relativeTo:nil];
    [_web loadRequest:[NSURLRequest requestWithURL:entry(word) cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:8]];
    [self armTimeout];
}
- (void)userContentController:(WKUserContentController *)u didReceiveScriptMessage:(WKScriptMessage *)m{
    if(m.webView!=_web||!m.frameInfo.isMainFrame||![m.body isKindOfClass:NSString.class]||
      (!isCambridge(m.frameInfo.request.URL)&&!([m.frameInfo.securityOrigin.protocol isEqual:@"https"]&&[m.frameInfo.securityOrigin.host isEqual:@"dictionary.cambridge.org"])))return;
    if([m.body isEqual:@"playing"]){
        _ready=YES;_playing=YES;self.onStatus(@"Cambridge · UK  英式录音",NO);
        NSUInteger g=_generation;
        afterSec(60,^{if(self.generation==g&&!self.playing)[self discardWeb];});
    }else if([m.body isEqual:@"ended"]){_playing=NO;}
    else if([m.body isEqual:@"different"]){[self local:@"保留原词形"];}
    else if([m.body isEqual:@"missing"]){[self local:@"没有英音录音"];}
    else if([m.body isEqual:@"error"]){[self local:@"录音未能播放"];}
}
- (void)webView:(WKWebView *)web decidePolicyForNavigationAction:(WKNavigationAction *)a decisionHandler:(void(^)(WKNavigationActionPolicy))handler {
    BOOL ok=a.targetFrame.mainFrame&&isCambridge(a.request.URL);
    handler(ok?WKNavigationActionPolicyAllow:WKNavigationActionPolicyCancel);
    if(!ok&&a.targetFrame.mainFrame&&web==_web&&!_ready)[self local:@"网页跳转"];
}
- (void)failed:(WKWebView *)web error:(NSError *)err {
    if(web==_web&&!_ready&&err.code!=NSURLErrorCancelled)[self local:@"网络不可用"];
}
- (void)webView:(WKWebView *)w didFailProvisionalNavigation:(WKNavigation *)n withError:(NSError *)e{[self failed:w error:e];}
- (void)webView:(WKWebView *)w didFailNavigation:(WKNavigation *)n withError:(NSError *)e{[self failed:w error:e];}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)w{
    if(w==_web){if(!_ready)[self local:@"网页不可用"];else [self discardWeb];}
}
@end
