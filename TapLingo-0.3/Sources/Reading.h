#import <Cocoa/Cocoa.h>
#import <ApplicationServices/ApplicationServices.h>
#import <AVFoundation/AVFoundation.h>
#import <WebKit/WebKit.h>
#import <Vision/Vision.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <Carbon/Carbon.h>
#import <dlfcn.h>
#import "Core.h"
#import "Target.h"

static NSString *clean(NSString *s){
    if(![s isKindOfClass:NSString.class]||s.length>90)return nil;
    NSMutableCharacterSet *edges=[NSCharacterSet.whitespaceAndNewlineCharacterSet mutableCopy];
    [edges addCharactersInString:@"“”‘’\"'.,?!()[]{}:;。，；、！？"];
    s=[s stringByTrimmingCharactersInSet:edges];
    if(!s.length||s.length>55)return nil;
    unichar b[56];[s getCharacters:b range:NSMakeRange(0,s.length)];
    if(wordAt(b,s.length,0).length!=s.length)return nil;
    s=[s stringByReplacingOccurrencesOfString:@"’" withString:@"'"];
    for(NSString *h in @[@"‐",@"‑"])s=[s stringByReplacingOccurrencesOfString:h withString:@"-"];
    return s;
}
static NSString *extract(NSString *s,NSUInteger pos) {
    if(![s isKindOfClass:NSString.class]||pos>=s.length)return nil;
    NSUInteger lo=pos>64?pos-64:0,n=MIN(s.length-lo,pos-lo+65);
    unichar b[132];[s getCharacters:b range:NSMakeRange(lo,n)];
    TLSpan r=wordAt(b,n,pos-lo);
    return r.length?clean([s substringWithRange:NSMakeRange(lo+r.start,r.length)]):nil;
}
static NSURL *entry(NSString *word) {
    NSString *slug=[word.lowercaseString stringByReplacingOccurrencesOfString:@"'" withString:@""];
    return [NSURL URLWithString:[@"https://dictionary.cambridge.org/dictionary/english/" stringByAppendingString:slug]];
}
static id readAX(id e,NSString *attr){
    if(!e||CFGetTypeID((__bridge CFTypeRef)e)!=AXUIElementGetTypeID())return nil;
    CFTypeRef val=NULL;
    AXUIElementCopyAttributeValue((__bridge AXUIElementRef)e,(__bridge CFStringRef)attr,&val);
    return CFBridgingRelease(val);
}
static id withAX(id e,NSString *attr,id arg){
    if(!e||!arg||CFGetTypeID((__bridge CFTypeRef)e)!=AXUIElementGetTypeID())return nil;
    CFTypeRef val=NULL;
    AXUIElementCopyParameterizedAttributeValue((__bridge AXUIElementRef)e,(__bridge CFStringRef)attr,(__bridge CFTypeRef)arg,&val);
    return CFBridgingRelease(val);
}
static bool unpack(id a,AXValueType type,void *out){
    return a && CFGetTypeID((__bridge CFTypeRef)a)==AXValueGetTypeID() && AXValueGetValue((__bridge AXValueRef)a,type,out);
}
static id wrapPoint(CGPoint pt){return CFBridgingRelease(AXValueCreate(kAXValueCGPointType,&pt));}
static id wrapRange(CFRange r){return CFBridgingRelease(AXValueCreate(kAXValueCFRangeType,&r));}
static BOOL secure(id el){
    return [readAX(el,@"AXSubrole") isEqual:@"AXSecureTextField"]||[readAX(el,@"AXProtectedContent") isEqual:@YES];
}

static TLBox tlBox(CGRect r){
    return (TLBox){r.origin.x,r.origin.y,r.size.width,r.size.height};
}
static BOOL belongs(id el, pid_t pid){
    pid_t owner=0;
    return el && CFGetTypeID((__bridge CFTypeRef)el)==AXUIElementGetTypeID() &&
        AXUIElementGetPid((__bridge AXUIElementRef)el,&owner)==kAXErrorSuccess && owner==pid;
}
// Only request the web accessibility tree when the user performs a lookup.
// Never toggle the global Accessibility preference or change editor content.
typedef enum { TLNative, TLElectron, TLChromium } TLHost;
static TLHost hostFor(NSRunningApplication *running){
    NSString *bid=running.bundleIdentifier.lowercaseString;
    NSString *framework=[running.bundleURL.path stringByAppendingPathComponent:@"Contents/Frameworks/Electron Framework.framework"];
    if([bid isEqualToString:@"md.obsidian"]||
       (framework.length&&[NSFileManager.defaultManager fileExistsAtPath:framework]))return TLElectron;
    for(NSString *prefix in @[@"com.google.chrome",@"org.chromium.chromium",@"com.microsoft.edgemac",
       @"com.brave.browser",@"company.thebrowser.browser",@"com.vivaldi.vivaldi"]){
        if([bid hasPrefix:prefix])return TLChromium;
    }
    return TLNative;
}
static void enableText(id app,TLHost host){
    if(host==TLNative)return;
    NSString *key=host==TLElectron?@"AXManualAccessibility":@"AXEnhancedUserInterface";
    if([readAX(app,key) isEqual:@YES])return;
    AXUIElementSetAttributeValue((__bridge AXUIElementRef)app,(__bridge CFStringRef)key,kCFBooleanTrue);
}
static NSString *smallValue(id el){
    id s=readAX(el,@"AXValue");
    if(![s isKindOfClass:NSString.class] && [readAX(el,@"AXRole") isEqual:@"AXStaticText"])s=readAX(el,@"AXTitle");
    return ([s isKindOfClass:NSString.class]&&[s length]<=200000)?s:nil;
}
static NSString *stringFor(id el,CFRange r){
    if(r.length<1||r.length>180||r.location<0)return nil;
    id s=withAX(el,@"AXStringForRange",wrapRange(r));
    if([s isKindOfClass:NSString.class]&&[s length]>0)return s;
    NSString *value=smallValue(el);
    if(r.location>(CFIndex)value.length||r.length>(CFIndex)value.length-r.location)return nil;
    return [value substringWithRange:NSMakeRange(r.location,r.length)];
}
static TLBox boundsFor(id el,NSString *attribute,id range){
    CGRect b=CGRectZero;
    unpack(withAX(el,attribute,range),kAXValueCGRectType,&b);
    return tlBox(b);
}
// Only an explicit selection shortcut can read a selection away from the
// pointer. Three-finger taps always use fresh pointer-relative evidence.
static NSString *selectedWord(id el){
    NSString *word=clean(readAX(el,@"AXSelectedText"));
    if(word)return word;
    id marker=readAX(el,@"AXSelectedTextMarkerRange");
    if(marker){
        word=clean(withAX(el,@"AXStringForTextMarkerRange",marker));
        if(word)return word;
    }
    CFRange r={0,0};
    if(unpack(readAX(el,@"AXSelectedTextRange"),kAXValueCFRangeType,&r)&&
       r.location>=0&&r.length>0&&r.length<=90)return clean(stringFor(el,r));
    return nil;
}
static TLBox frameFor(id el){
    CGPoint p;CGSize s;
    if(unpack(readAX(el,@"AXPosition"),kAXValueCGPointType,&p)&&
       unpack(readAX(el,@"AXSize"),kAXValueCGSizeType,&s))
        return (TLBox){p.x,p.y,s.width,s.height};
    return (TLBox){0};
}
static TLBox rangeBounds(id el,CFIndex index,CFIndex count){
    return boundsFor(el,@"AXBoundsForRange",wrapRange(CFRangeMake(index,count)));
}
static NSString *rangeWord(id el,CGPoint pt){
    CFRange hit;
    if(!unpack(withAX(el,@"AXRangeForPosition",wrapPoint(pt)),kAXValueCFRangeType,&hit)||
       hit.location<0||hit.location>LONG_MAX-128||hit.length<0||hit.length>2)return nil;
    id len=readAX(el,@"AXNumberOfCharacters");
    CFIndex n=[len isKindOfClass:NSNumber.class]?[len longLongValue]:0;
    CFIndex start=MAX(0,hit.location-60),end=hit.location+62;
    if(n>0)end=MIN(end,n);
    if(end<=start)return nil;
    NSString *text=stringFor(el,CFRangeMake(start,end-start));
    if(!text.length){
        NSString *full=smallValue(el);
        if(!full.length||(n>0&&n!=(CFIndex)full.length)||start>=(CFIndex)full.length)return nil;
        end=MIN(end,(CFIndex)full.length);
        text=[full substringWithRange:NSMakeRange(start,end-start)];
    }
    if(!text.length||text.length>128)return nil;
    unichar chars[128];[text getCharacters:chars range:NSMakeRange(0,text.length)];
    NSUInteger offset=hit.location-start;
    if(offset>text.length)return nil;
    for(NSUInteger pass=0;pass<=1&&pass<=offset;pass++){
        NSUInteger p=offset-pass;
        TLSpan w=wordAt(chars,text.length,p);
        if(!w.length)continue;
        TLBox b=rangeBounds(el,start+w.start,w.length);
        if(!tlWordBox(b,w.length,pt.x,pt.y))continue;
        TLBox glyph=rangeBounds(el,start+p,1),other={0};
        for(NSUInteger j=0;j<text.length;j++){
            if(j>=w.start&&j<w.start+w.length)continue;
            if(letter(chars[j])){other=rangeBounds(el,start+j,1);break;}
        }
        if(!tlVerifiedRange(b,glyph,other,w.length,pt.x,pt.y))continue;
        return clean([text substringWithRange:NSMakeRange(w.start,w.length)]);
    }
    return nil;
}
static NSString *markerWord(id el,CGPoint pt){
    id m=withAX(el,@"AXTextMarkerForPosition",wrapPoint(pt));
    if(!m)return nil;
    TLBox rects[2]={0};
    NSMutableArray *words=[NSMutableArray array];
    for(NSString *key in @[@"AXLeftWordTextMarkerRangeForTextMarker",@"AXRightWordTextMarkerRangeForTextMarker"]){
        id r=withAX(el,key,m);
        NSString *word=clean(withAX(el,@"AXStringForTextMarkerRange",r));
        if(!word)continue;
        TLBox b=boundsFor(el,@"AXBoundsForTextMarkerRange",r);
        if(!tlWordBox(b,word.length,pt.x,pt.y))continue;
        if(words.count&&[words[0] isEqual:word]&&tlOverlaps(rects[0],b))continue;
        if(tlOverlaps(frameFor(el),b)&&[smallValue(el) length]>word.length+2){
            TLBox frame=frameFor(el);
            if(b.w>=frame.w*.96&&b.h>=frame.h*.88)continue;
        }
        rects[words.count]=b;[words addObject:word];
    }
    int best=tlChoose(rects,(int)words.count,pt.x,pt.y);
    return best<0?nil:words[best];
}
static NSString *staticWord(id el,CGPoint pt){
    NSString *line=smallValue(el);
    if(!line.length||line.length>1024)return nil;
    NSString *only=clean(line);
    if(only)return tlWordBox(frameFor(el),only.length,pt.x,pt.y)?only:nil;
    unichar chars[1024];[line getCharacters:chars range:NSMakeRange(0,line.length)];
    TLBox rects[48]={0};TLSpan spans[48]={0};
    int count=0;
    for(NSUInteger p=0;p<line.length;p++){
        TLSpan span=wordAt(chars,line.length,p);
        if(!span.length)continue;
        if(count>=48)return nil;
        spans[count]=span;
        rects[count]=rangeBounds(el,span.start,span.length);
        // If two independent words have the same bounds, this provider
        // exposes a line. Do not allow the first word to win the lookup.
        if(!tlUsable(rects[count])||(count&&tlOverlaps(rects[count-1],rects[count])))return nil;
        count++;p=span.start+span.length-1;
    }
    int best=tlChoose(rects,count,pt.x,pt.y);
    if(best<0||!tlWordBox(rects[best],spans[best].length,pt.x,pt.y))return nil;
    TLSpan span=spans[best];
    return clean([line substringWithRange:NSMakeRange(span.start,span.length)]);
}
static void addPath(NSMutableArray *chain,id el,pid_t pid,BOOL *blocked){
    for(int i=0;el&&i<14;i++){
        if(!belongs(el,pid)||[chain containsObject:el])break;
        if(secure(el)){*blocked=YES;return;}
        NSString *role=readAX(el,@"AXRole");
        if([role isEqual:@"AXWindow"]||[role isEqual:@"AXApplication"])break;
        [chain addObject:el];
        if([role isEqual:@"AXWebArea"])break;
        el=readAX(el,@"AXParent");
    }
}
static NSString *findWord(CGPoint pt,pid_t pid,TLHost host,BOOL initial,BOOL manual,BOOL screenFirst,BOOL *blocked,NSString **via){
    if(!AXIsProcessTrusted()||pid<1){*blocked=YES;return nil;}
    AXUIElementRef root=AXUIElementCreateApplication(pid);
    if(!root)return nil;
    AXUIElementSetMessagingTimeout(root,0.14);
    id app=CFBridgingRelease(root);
    if(initial)enableText(app,host);
    id focus=readAX(app,@"AXFocusedUIElement");
    if(secure(focus)){*blocked=YES;return nil;}
    AXUIElementRef hit=NULL;
    AXUIElementCopyElementAtPosition((__bridge AXUIElementRef)app,pt.x,pt.y,&hit);
    if(!hit){
        AXUIElementRef sys=AXUIElementCreateSystemWide();
        AXUIElementCopyElementAtPosition(sys,pt.x,pt.y,&hit);CFRelease(sys);
    }
    id leaf=CFBridgingRelease(hit);
    if(!belongs(leaf,pid))leaf=nil;
    NSMutableArray *nodes=[NSMutableArray array];
    if(manual)addPath(nodes,focus,pid,blocked);
    if(*blocked)return nil;
    addPath(nodes,leaf,pid,blocked);
    if(*blocked)return nil;
    NSUInteger atPoint=nodes.count;
    if(!manual)addPath(nodes,focus,pid,blocked);
    if(*blocked)return nil;
    if(screenFirst)return nil;
    if(manual)for(id el in nodes){
        NSString *w=selectedWord(el);
        if(w){*via=@"选中文字";return w;}
    }
    NSUInteger i=0;
    for(id el in nodes){
        BOOL under=i++<atPoint;
        NSString *role=readAX(el,@"AXRole");
        if([role isEqual:@"AXStaticText"]&&[el isEqual:leaf]){
            NSString *w=staticWord(el,pt);
            if(w){*via=@"页面文字";return w;}
        }
        // A focused control in a different part of the window may return the
        // word closest to its caret. Ignore it unless the pointer is inside.
        if(!under||manual){
            CGPoint origin;CGSize size;
            if(unpack(readAX(el,@"AXPosition"),kAXValueCGPointType,&origin)&&
               unpack(readAX(el,@"AXSize"),kAXValueCGSizeType,&size)&&size.width>0&&size.height>0&&
               !tlHit((TLBox){origin.x,origin.y,size.width,size.height},pt.x,pt.y,2,2))continue;
        }
        NSString *w=rangeWord(el,pt);
        if(w){*via=@"指针取词";return w;}
        w=markerWord(el,pt);
        if(w){*via=@"网页取词";return w;}
    }
    return nil;
}
