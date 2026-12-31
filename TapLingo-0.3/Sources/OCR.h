#import "Highlight.h"
// Each lookup uses at most one in-memory crop. Check the native Look Up
// highlight before interpreting text ranges supplied by the Vision framework.
typedef NS_ENUM(NSInteger, TLOCRStatus){TLOK, TLHighlighted, TLCaptureFailed, TLRecognitionFailed, TLNoWord};
static NSArray<VNRecognizedTextObservation *> *observe(CGImageRef im,BOOL quick,BOOL *ok){
    VNRecognizeTextRequest *req=[VNRecognizeTextRequest new];
    req.recognitionLevel=quick?VNRequestTextRecognitionLevelFast:VNRequestTextRecognitionLevelAccurate;
    req.recognitionLanguages=@[@"en-US"];req.usesLanguageCorrection=NO;req.minimumTextHeight=.035f;
    VNImageRequestHandler *handler=[[VNImageRequestHandler alloc]initWithCGImage:im options:@{}];
    if(![handler performRequests:@[req] error:nil])return nil;
    *ok=YES;return req.results;
}
static NSString *singleWord(CGImageRef image,BOOL *ok){
    for(int pass=0;pass<2;pass++){
        NSString *answer=nil;
        BOOL conflict=NO;
        for(VNRecognizedTextObservation *obs in observe(image,pass>0,ok)){
            VNRecognizedText *c=[obs topCandidates:1].firstObject;
            if(!c||c.confidence<.32f)continue;
            NSString *word=clean(c.string);
            if(!word||(answer&&![answer isEqualToString:word])){conflict=YES;break;}
            answer=word;
        }
        if(answer&&!conflict)return answer;
    }
    return nil;
}
static NSString *highlighted(CGImageRef img,CGRect clip,CGPoint pt,BOOL *ok,TLBox *highlight){
    size_t w=CGImageGetWidth(img),h=CGImageGetHeight(img);
    if(!w||!h||w>4096||h>768)return nil;
    double sx=w/clip.size.width,sy=h/clip.size.height;
    uint8_t *rgba=calloc(w*h,4);
    if(!rgba)return nil;
    CGColorSpaceRef rgbSpace=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef ctx=CGBitmapContextCreate(rgba,w,h,8,4*w,rgbSpace,
        kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(rgbSpace);
    if(!ctx){free(rgba);return nil;}
    CGContextDrawImage(ctx,CGRectMake(0,0,w,h),img);
    CGContextRelease(ctx);
    TLHighlight found=tlDetect(rgba,(int)w,(int)h,(pt.x-clip.origin.x)*sx,(pt.y-clip.origin.y)*sy,sy);
    int width=0,height=0;
    uint8_t *gray=tlIsolate(rgba,(int)w,(int)h,found,&width,&height);
    free(rgba);
    if(!gray)return nil;
    *highlight=(TLBox){clip.origin.x+found.x/sx,clip.origin.y+found.y/sy,found.w/sx,found.h/sy};
    CGColorSpaceRef graySpace=CGColorSpaceCreateDeviceGray();
    CGContextRef mono=CGBitmapContextCreate(gray,width,height,8,width,graySpace,(CGBitmapInfo)kCGImageAlphaNone);
    CGColorSpaceRelease(graySpace);
    CGImageRef isolated=mono?CGBitmapContextCreateImage(mono):NULL;
    if(mono)CGContextRelease(mono);
    NSString *word=isolated?singleWord(isolated,ok):nil;
    if(isolated)CGImageRelease(isolated);
    free(gray);
    return word;
}
// Some recognition systems report a sentence box for every subrange.
// Reject duplicate boxes, then try the character-level (fast) recognizer.
static NSString *readRegion(CGImageRef img,CGRect clip,CGPoint pt,TLBox highlight,BOOL *succeeded){
    for(int pass=0;pass<2;pass++){
        TLBox rects[128]={0};
        NSMutableArray<NSString *> *words=[NSMutableArray array];
        for(VNRecognizedTextObservation *obs in observe(img,pass>0,succeeded)){
            VNRecognizedText *candidate=[obs topCandidates:1].firstObject;
            if(!candidate||candidate.confidence<.35f)continue;
            NSString *line=candidate.string;
            if(!line.length||line.length>1024)continue;
            unichar chars[1024];[line getCharacters:chars range:NSMakeRange(0,line.length)];
            BOOL single=clean(line)!=nil;
            for(NSUInteger p=0;p<line.length&&words.count<128;p++){
                TLSpan span=wordAt(chars,line.length,p);
                if(!span.length)continue;
                p=span.start+span.length-1;
                NSRange r=NSMakeRange(span.start,span.length);
                VNRectangleObservation *loc=[candidate boundingBoxForRange:r error:nil];
                if(!loc&&!single)continue;
                TLBox unit=tlBox(loc?loc.boundingBox:obs.boundingBox);
                if(!single&&unit.w>=obs.boundingBox.size.width*.98&&line.length>span.length+2)continue;
                TLBox b=tlFromVision(tlBox(clip),unit);
                if(!tlUsable(b))continue;
                if(tlUsable(highlight)&&(!tlOverlaps(highlight,b)||b.w>highlight.w*1.25+4))continue;
                NSString *word=clean([line substringWithRange:r]);
                if(word){rects[words.count]=b;[words addObject:word];}
            }
        }
        int index=tlChoose(rects,(int)words.count,pt.x,pt.y);
        if(index>=0)return words[index];
    }
    return nil;
}
static NSString *recognize(CGImageRef img,CGRect clip,CGPoint pt,TLOCRStatus *status){
    BOOL ok=NO;
    TLBox highlight={0};
    NSString *result=highlighted(img,clip,pt,&ok,&highlight);
    if(result){*status=TLHighlighted;return result;}
    if(tlUsable(highlight))pt=CGPointMake(highlight.x+highlight.w/2,highlight.y+highlight.h/2);
    CGRect row=CGRectIntersection(clip,CGRectMake(clip.origin.x,floor(pt.y)-21,clip.size.width,42));
    if(row.size.height>=20&&row.size.height<clip.size.height){
        double factor=CGImageGetHeight(img)/clip.size.height;
        CGRect pixels=CGRectIntegral(CGRectMake(0,(row.origin.y-clip.origin.y)*factor,
                                                CGImageGetWidth(img),row.size.height*factor));
        CGImageRef narrow=CGImageCreateWithImageInRect(img,pixels);
        if(narrow){result=readRegion(narrow,row,pt,highlight,&ok);CGImageRelease(narrow);}
    }
    if(!result)result=readRegion(img,clip,pt,highlight,&ok);
    *status=result?(tlUsable(highlight)?TLHighlighted:TLOK):(ok?TLNoWord:TLRecognitionFailed);
    return result;
}
static void ocrAt(CGPoint pt,void(^completion)(NSString *,TLOCRStatus)){
    uint32_t count=0;CGDirectDisplayID display;
    CGGetDisplaysWithPoint(pt,1,&display,&count);
    if(!count){completion(nil,TLCaptureFailed);return;}
    CGRect clip=CGRectIntersection(CGDisplayBounds(display),CGRectMake(floor(pt.x)-240,floor(pt.y)-41,480,82));
    if(clip.size.width<30||clip.size.height<15){completion(nil,TLCaptureFailed);return;}
    [SCScreenshotManager captureImageInRect:clip completionHandler:^(CGImageRef img,NSError *err){
        if(err||!img){dispatch_async(dispatch_get_main_queue(),^{completion(nil,TLCaptureFailed);});return;}
        CGImageRetain(img);
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
            @autoreleasepool {
                TLOCRStatus status=TLNoWord;
                NSString *word=recognize(img,clip,pt,&status);
                CGImageRelease(img);
                dispatch_async(dispatch_get_main_queue(),^{completion(word,status);});
            }
        });
    }];
}
