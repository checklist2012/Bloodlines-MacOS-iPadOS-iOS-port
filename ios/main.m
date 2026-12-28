#import <UIKit/UIKit.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <pthread.h>
#include <stdlib.h>
#include <os/proc.h>
#include <mach/mach.h>
#include "bl_file_log.h"
#include "bl_ios.h"
#include "bl_game_root.h"
#include "bl_platform_keys.h"
#include "bl_thumbstick.h"

int bl_boot_main(int argc,char **argv);

static void log_uncaught_exception(NSException *exception) {
    fprintf(stderr,"[ios] uncaught Objective-C exception: %s: %s\n",
            exception.name.UTF8String,exception.reason.UTF8String ?: "(none)");
    fprintf(stderr,"[ios] exception stack: %s\n",
            [exception.callStackSymbols componentsJoinedByString:@"\n"].UTF8String ?: "(none)");
}

static void log_memory(const char *stage) {
    task_vm_info_data_t vm={0};
    mach_msg_type_number_t count=TASK_VM_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_VM_INFO,(task_info_t)&vm,&count)==KERN_SUCCESS)
        fprintf(stderr,"[ios] %s: footprint %llu MiB; available %zu MiB\n",stage,
                (unsigned long long)(vm.phys_footprint>>20),os_proc_available_memory()>>20);
    else fprintf(stderr,"[ios] %s: process memory available %zu MiB\n",stage,os_proc_available_memory()>>20);
}

static void *game_worker(void *arg) {
    @autoreleasepool {
        NSDictionary *session=(__bridge_transfer NSDictionary*)arg;
        NSString *root=session[@"root"];
        void (^completion)(int)=session[@"completion"];
        char *argv[]={"Bloodlines",(char*)root.fileSystemRepresentation,NULL};
        fprintf(stderr,"[ios] game worker entered\n");
        log_memory("before boot");
        int rc=bl_boot_main(2,argv);
        fprintf(stderr,"[ios] game worker returned %d\n",rc);
        dispatch_async(dispatch_get_main_queue(),^{completion(rc);});
    }
    return NULL;
}
// Prefer the expected Game folder, but accept Games or one directory nested
// inside either (a common Files copy operation). Prefer a valid UP tree if
// multiple candidates exist; never copy or modify game data.
static NSString *find_game_root(NSString *docs) {
    NSFileManager *fm=NSFileManager.defaultManager;
    NSMutableArray<NSString *> *candidates=[NSMutableArray new];
    for(NSString *name in @[@"Game",@"Games"]){
        NSString *base=[docs stringByAppendingPathComponent:name];
        if(bl_game_root_valid(base.fileSystemRepresentation))[candidates addObject:base];
        NSArray<NSString *> *children=[[fm contentsOfDirectoryAtPath:base error:nil]
                                      sortedArrayUsingSelector:@selector(localizedStandardCompare:)];
        for(NSString *child in children){
            if([child hasPrefix:@"."])continue;
            NSString *path=[base stringByAppendingPathComponent:child];
            if(bl_game_root_valid(path.fileSystemRepresentation))[candidates addObject:path];
        }
    }
    for(NSString *path in candidates)if(bl_game_up_status(path.fileSystemRepresentation)>0)return path;
    return candidates.firstObject;
}

@interface BLControls : UIView @end

@interface BLGameView : UIView <UIKeyInput>
- (void)syncInputMode;
- (void)resetInput;
- (void)toggleKeyboard;
- (void)closeKeyboard;
- (BOOL)movementKey:(NSInteger)key down:(BOOL)down;
@end
@implementation BLGameView {
    UITouch *_moveTouch, *_lookTouch, *_menuTouch;
    UIView *_rings[2], *_knobs[2];
    CGPoint _origins[2];
    unsigned _stickMask, _buttonMask, _sentMask;
    BOOL _playing;
    UIToolbar *_keyboardBar;
}
+ (Class)layerClass { return CAMetalLayer.class; }
- (BOOL)canBecomeFirstResponder { return YES; }
- (BOOL)hasText { return YES; } // allow backspace even though the game owns the text
- (UIKeyboardType)keyboardType { return UIKeyboardTypeASCIICapable; }
- (UITextAutocorrectionType)autocorrectionType { return UITextAutocorrectionTypeNo; }
- (UITextSpellCheckingType)spellCheckingType { return UITextSpellCheckingTypeNo; }
- (UITextAutocapitalizationType)autocapitalizationType { return UITextAutocapitalizationTypeNone; }
- (UIReturnKeyType)returnKeyType { return UIReturnKeyDefault; }
- (BOOL)enablesReturnKeyAutomatically { return NO; }
- (void)insertText:(NSString *)text {
    // Match the Windows ANSI path used by the game. Do not retain or log
    // names, passwords or codes entered into the software keyboard.
    NSData *data=[text dataUsingEncoding:NSWindowsCP1252StringEncoding allowLossyConversion:NO];
    const uint8_t *bytes=data.bytes;
    for(NSUInteger i=0;i<MIN(data.length,256);i++)bl_ios_enqueue_text(bytes[i]);
}
- (void)deleteBackward { bl_ios_enqueue_text(8); }
- (void)keyboardTab { bl_ios_enqueue_text(9); }
- (void)keyboardReturn { bl_ios_enqueue_text(13); }
- (UIView *)inputAccessoryView {
    if(!_keyboardBar){
        _keyboardBar=[[UIToolbar alloc] initWithFrame:CGRectMake(0,0,320,44)];
        UIBarButtonItem *tab=[[UIBarButtonItem alloc] initWithTitle:@"Tab" style:UIBarButtonItemStylePlain target:self action:@selector(keyboardTab)];
        UIBarButtonItem *enter=[[UIBarButtonItem alloc] initWithTitle:@"Enter" style:UIBarButtonItemStylePlain target:self action:@selector(keyboardReturn)];
        UIBarButtonItem *space=[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemFlexibleSpace target:nil action:nil];
        UIBarButtonItem *done=[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(closeKeyboard)];
        _keyboardBar.items=@[tab,enter,space,done];
    }
    return _keyboardBar;
}
- (void)toggleKeyboard {
    if(self.isFirstResponder){[self closeKeyboard];return;}
    [self resetInput];bl_ios_set_text_input(1);
    if(![self becomeFirstResponder])bl_ios_set_text_input(0);
}
- (void)closeKeyboard {
    if(self.isFirstResponder)[self resignFirstResponder];
    bl_ios_set_text_input(0);
}
- (BOOL)resignFirstResponder {
    BOOL ok=[super resignFirstResponder];
    if(ok)bl_ios_set_text_input(0);
    return ok;
}
- (void)sendPosition:(CGPoint)p {
    uint32_t w,h; bl_ios_guest_size(&w,&h);
    if(self.bounds.size.width<=0 || self.bounds.size.height<=0) return;
    CGFloat x=MIN(MAX(p.x/self.bounds.size.width,0),0.999);
    CGFloat y=MIN(MAX(p.y/self.bounds.size.height,0),0.999);
    bl_ios_enqueue_position((uint32_t)(x*w),(uint32_t)(y*h));
}
- (void)publishMovement {
    unsigned mask=_stickMask|_buttonMask;
    const uint16_t keys[]={kVK_ANSI_A,kVK_ANSI_W,kVK_ANSI_S,kVK_ANSI_D};
    for(unsigned i=0;i<4;i++) if((_sentMask^mask)&(1u<<i))
        bl_ios_enqueue_key(keys[i],(mask>>i)&1);
    _sentMask=mask;
}
- (BOOL)movementKey:(NSInteger)key down:(BOOL)down {
    unsigned bit=key==kVK_ANSI_A?BL_STICK_A:key==kVK_ANSI_W?BL_STICK_W:
                 key==kVK_ANSI_S?BL_STICK_S:key==kVK_ANSI_D?BL_STICK_D:0;
    if(!bit)return NO;
    if(down)_buttonMask|=bit;else _buttonMask&=~bit;
    [self publishMovement];return YES;
}
- (void)showStick:(NSUInteger)i at:(CGPoint)p {
    if(!_rings[i]){
        UIView *ring=[[UIView alloc] initWithFrame:CGRectMake(0,0,108,108)];
        ring.userInteractionEnabled=NO;ring.backgroundColor=[UIColor colorWithWhite:0 alpha:.23];
        ring.layer.cornerRadius=54;ring.layer.borderWidth=2;
        ring.layer.borderColor=[UIColor colorWithWhite:1 alpha:.48].CGColor;
        UIView *knob=[[UIView alloc] initWithFrame:CGRectMake(0,0,40,40)];
        knob.userInteractionEnabled=NO;knob.backgroundColor=[UIColor colorWithWhite:1 alpha:.35];
        knob.layer.cornerRadius=20;[ring addSubview:knob];[self addSubview:ring];
        _rings[i]=ring;_knobs[i]=knob;
    }
    _origins[i]=p;_rings[i].center=p;_knobs[i].center=CGPointMake(54,54);
    _rings[i].hidden=NO;
}
- (void)updateStick:(NSUInteger)i touch:(UITouch*)touch {
    CGPoint p=[touch locationInView:self];
    float x=(p.x-_origins[i].x)/54, y=(p.y-_origins[i].y)/54;
    float length=hypotf(x,y);
    if(length>1){x/=length;y/=length;}
    _knobs[i].center=CGPointMake(54+34*x,54+34*y);
    if(i==0){_stickMask=bl_stick_walk(x,y);[self publishMovement];}
    else {int dx,dy;bl_stick_look(x,y,&dx,&dy);bl_ios_set_look(dx,dy);}
}
- (void)resetInput {
    if(_menuTouch)bl_ios_enqueue_button(0,0);
    _menuTouch=nil;_moveTouch=nil;_lookTouch=nil;
    _rings[0].hidden=YES;_rings[1].hidden=YES;
    _stickMask=_buttonMask=0;[self publishMovement];bl_ios_set_look(0,0);
}
- (void)syncInputMode {
    BOOL playing=bl_ios_active()&&bl_ios_captured()&&!self.isFirstResponder;
    if(playing!=_playing||!bl_ios_active()){[self resetInput];_playing=playing;}
}
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;[self syncInputMode];
    if(!bl_ios_active())return;
    for(UITouch *touch in touches){
        CGPoint p=[touch locationInView:self];
        if(!_playing){
            if(!_menuTouch){_menuTouch=touch;[self sendPosition:p];bl_ios_enqueue_button(0,1);}
        }else if(p.x<CGRectGetMidX(self.bounds)){
            if(!_moveTouch){_moveTouch=touch;[self showStick:0 at:p];}
        }else if(!_lookTouch){_lookTouch=touch;[self showStick:1 at:p];}
    }
}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {
    (void)event;[self syncInputMode];
    if(_menuTouch&&[touches containsObject:_menuTouch])[self sendPosition:[_menuTouch locationInView:self]];
    if(_moveTouch&&[touches containsObject:_moveTouch])[self updateStick:0 touch:_moveTouch];
    if(_lookTouch&&[touches containsObject:_lookTouch])[self updateStick:1 touch:_lookTouch];
}
- (void)finish:(NSSet<UITouch *> *)touches {
    if(_menuTouch&&[touches containsObject:_menuTouch]){bl_ios_enqueue_button(0,0);_menuTouch=nil;}
    if(_moveTouch&&[touches containsObject:_moveTouch]){
        _moveTouch=nil;_rings[0].hidden=YES;_stickMask=0;[self publishMovement];
    }
    if(_lookTouch&&[touches containsObject:_lookTouch]){
        _lookTouch=nil;_rings[1].hidden=YES;bl_ios_set_look(0,0);
    }
}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { (void)event;[self finish:touches]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event { (void)event;[self finish:touches]; }
@end

@interface BLController : UIViewController
- (void)sceneResign;
- (void)sceneResume;
@end
@implementation BLController {
    BLGameView *_game;
    UILabel *_status;
    UIScrollView *_launcher;
    NSString *_gameRoot;
    UIButton *_start;
    UISwitch *_audio;
    UILabel *_audioLabel, *_consoleLabel;
    UISwitch *_console;
    UISegmentedControl *_fps;
    UIButton *_shareLog;
    UIView *_controls;
    CADisplayLink *_layoutTimer;
    BOOL _started, _showWASD;
    CGRect _controlBounds;
    NSTimeInterval _nextMemoryLog;
}
- (BOOL)prefersStatusBarHidden { return YES; }
- (BOOL)prefersHomeIndicatorAutoHidden { return YES; }
- (void)viewDidLoad {
    [super viewDidLoad]; self.view.backgroundColor=UIColor.blackColor;
    _launcher=[UIScrollView new];_launcher.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:_launcher];
    UIView *panel=[UIView new];panel.translatesAutoresizingMaskIntoConstraints=NO;[_launcher addSubview:panel];
    UILayoutGuide *safe=self.view.safeAreaLayoutGuide,*content=_launcher.contentLayoutGuide,*viewport=_launcher.frameLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [_launcher.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [_launcher.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [_launcher.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [_launcher.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor],
        [panel.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [panel.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [panel.topAnchor constraintEqualToAnchor:content.topAnchor],
        [panel.bottomAnchor constraintEqualToAnchor:content.bottomAnchor],
        [panel.widthAnchor constraintEqualToAnchor:viewport.widthAnchor],
        [panel.heightAnchor constraintGreaterThanOrEqualToAnchor:viewport.heightAnchor]
    ]];
    _status=[UILabel new]; _status.textColor=UIColor.whiteColor; _status.numberOfLines=0; _status.textAlignment=NSTextAlignmentCenter;
    _status.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_status];
    _start=[UIButton buttonWithType:UIButtonTypeSystem];
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
    [[NSFileManager defaultManager] createDirectoryAtPath:[docs stringByAppendingPathComponent:@"Game"] withIntermediateDirectories:YES attributes:nil error:nil];
    _status.text=@"Local runtime build\nCopy your own supported game directory to Files → On My iPhone/iPad → Bloodlines → Game, then press Start. The app expects the Vampire/ directory inside Game.\nAfter a crash, see vamplog.txt in the Bloodlines folder.";
    [_start setTitle:@"Start" forState:UIControlStateNormal];
    [_start addTarget:self action:@selector(start) forControlEvents:UIControlEventTouchUpInside];
    _start.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_start];
    _audio=[UISwitch new];_audio.on=YES;_audio.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_audio];
    _audioLabel=[UILabel new];_audioLabel.text=@"Game audio";_audioLabel.textColor=UIColor.whiteColor;
    _audioLabel.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_audioLabel];
    _console=[UISwitch new];_console.on=YES;_console.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_console];
    _consoleLabel=[UILabel new];_consoleLabel.text=@"Developer console";_consoleLabel.textColor=UIColor.whiteColor;_consoleLabel.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_consoleLabel];
    _fps=[[UISegmentedControl alloc] initWithItems:@[@"30 FPS",@"60 FPS"]];_fps.selectedSegmentIndex=UIDevice.currentDevice.userInterfaceIdiom==UIUserInterfaceIdiomPhone?0:1;_fps.translatesAutoresizingMaskIntoConstraints=NO;[panel addSubview:_fps];
    _shareLog=[UIButton buttonWithType:UIButtonTypeSystem];[_shareLog setTitle:@"Share last log" forState:UIControlStateNormal];_shareLog.translatesAutoresizingMaskIntoConstraints=NO;
    [_shareLog addTarget:self action:@selector(shareLog:) forControlEvents:UIControlEventTouchUpInside];[panel addSubview:_shareLog];
    [NSLayoutConstraint activateConstraints:@[
        [_status.centerXAnchor constraintEqualToAnchor:panel.centerXAnchor],
        [_status.topAnchor constraintGreaterThanOrEqualToAnchor:panel.topAnchor constant:12],
        [_status.widthAnchor constraintLessThanOrEqualToAnchor:panel.widthAnchor multiplier:.85],
        [_start.topAnchor constraintEqualToAnchor:_status.bottomAnchor constant:12],
        [_start.centerXAnchor constraintEqualToAnchor:panel.centerXAnchor],
        [_audio.topAnchor constraintEqualToAnchor:_start.bottomAnchor constant:8],
        [_audio.leadingAnchor constraintEqualToAnchor:panel.centerXAnchor constant:90],
        [_audioLabel.centerYAnchor constraintEqualToAnchor:_audio.centerYAnchor],
        [_audioLabel.trailingAnchor constraintEqualToAnchor:_audio.leadingAnchor constant:-12],
        [_console.topAnchor constraintEqualToAnchor:_audio.bottomAnchor constant:12],
        [_console.leadingAnchor constraintEqualToAnchor:_audio.leadingAnchor],
        [_consoleLabel.centerYAnchor constraintEqualToAnchor:_console.centerYAnchor],
        [_consoleLabel.trailingAnchor constraintEqualToAnchor:_console.leadingAnchor constant:-12],
        [_fps.topAnchor constraintEqualToAnchor:_console.bottomAnchor constant:12],
        [_fps.centerXAnchor constraintEqualToAnchor:panel.centerXAnchor],
        [_shareLog.topAnchor constraintEqualToAnchor:_fps.bottomAnchor constant:10],
        [_shareLog.centerXAnchor constraintEqualToAnchor:panel.centerXAnchor],
        [_shareLog.bottomAnchor constraintLessThanOrEqualToAnchor:panel.bottomAnchor constant:-12]
    ]];
    NSLayoutConstraint *center=[_status.centerYAnchor constraintEqualToAnchor:panel.centerYAnchor constant:-100];
    center.priority=UILayoutPriorityDefaultLow;center.active=YES;
    NSLayoutConstraint *fit=[panel.heightAnchor constraintEqualToAnchor:viewport.heightAnchor];
    fit.priority=UILayoutPriorityDefaultHigh;fit.active=YES;
    [self refreshGameStatus];
}
- (void)shareLog:(UIButton*)sender {
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
    NSString *source=[docs stringByAppendingPathComponent:@"vamplog.txt"];
    NSString *dir=[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString];
    NSString *snapshot=[dir stringByAppendingPathComponent:@"vamplog.txt"];
    NSFileManager *fm=NSFileManager.defaultManager;NSError *err=nil;
    if(![fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:&err]||
       ![fm copyItemAtPath:source toPath:snapshot error:&err]){
        [fm removeItemAtPath:dir error:nil];
        _status.text=[NSString stringWithFormat:@"Log unavailable: %@",err.localizedDescription];return;
    }
    UIActivityViewController *vc=[[UIActivityViewController alloc] initWithActivityItems:@[[NSURL fileURLWithPath:snapshot]] applicationActivities:nil];
    vc.popoverPresentationController.sourceView=sender;vc.popoverPresentationController.sourceRect=sender.bounds;
    vc.completionWithItemsHandler=^(UIActivityType type,BOOL completed,NSArray *items,NSError *error){
        (void)type;(void)completed;(void)items;(void)error;[fm removeItemAtPath:dir error:nil];
    };
    [self presentViewController:vc animated:YES completion:nil];
}
- (void)refreshGameStatus {
    if(_started)return;
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
    _gameRoot=find_game_root(docs);
    if(!_gameRoot){
        _status.text=@"Copy your game folder into Files → On My iPhone/iPad → Bloodlines → Game. Vampire and Unofficial_Patch should be beside each other.";
        return;
    }
    int up=bl_game_up_status(_gameRoot.fileSystemRepresentation);
    NSString *patch=up>0?@"Unofficial Patch detected":up<0?@"Unofficial Patch folder incomplete — base game":@"Unofficial Patch not found — base game";
    NSString *relative=[_gameRoot substringFromIndex:MIN(docs.length+1,_gameRoot.length)];
    _status.text=[NSString stringWithFormat:@"%@\n%@\nLog: vamplog.txt",patch,relative];
}
- (void)sceneResign {
    [_game closeKeyboard];[_game resetInput];
    _layoutTimer.paused=YES;
}
- (void)sceneResume {
    if(!_started){[self refreshGameStatus];return;}
    [_game resetInput];
    uint32_t w,h;bl_ios_guest_size(&w,&h);
    ((CAMetalLayer*)_game.layer).drawableSize=CGSizeMake(w,h);
    [self relayout];_layoutTimer.paused=NO;
}
- (void)keyboardToggle:(UIButton*)sender { (void)sender;[_game toggleKeyboard]; }
- (void)down:(UIButton*)b { if([_game movementKey:b.tag down:YES])return; if(b.tag>=1000)bl_ios_enqueue_button((int)b.tag-1000,1);else bl_ios_enqueue_key((uint16_t)b.tag,1); }
- (void)up:(UIButton*)b { if([_game movementKey:b.tag down:NO])return; if(b.tag>=1000)bl_ios_enqueue_button((int)b.tag-1000,0);else bl_ios_enqueue_key((uint16_t)b.tag,0); }
- (UIButton*)control:(NSString*)title tag:(NSInteger)tag {
    UIButton *b=[UIButton buttonWithType:UIButtonTypeSystem];b.tag=tag;[b setTitle:title forState:UIControlStateNormal];
    b.backgroundColor=[UIColor colorWithWhite:0 alpha:.55];b.layer.cornerRadius=9;b.tintColor=UIColor.whiteColor;
    [b addTarget:self action:@selector(down:) forControlEvents:UIControlEventTouchDown];
    [b addTarget:self action:@selector(up:) forControlEvents:UIControlEventTouchUpInside|UIControlEventTouchUpOutside|UIControlEventTouchCancel];
    return b;
}
- (void)toggleWASD:(UIButton*)sender {
    _showWASD=!_showWASD;
    for(NSUInteger i=0;i<4;i++){
        UIButton *b=(UIButton*)_controls.subviews[i];
        if(!_showWASD)[_game movementKey:b.tag down:NO];
        b.hidden=!_showWASD;
    }
    sender.alpha=_showWASD?1:.6;
}
- (void)relayout {
    if(!_game)return;
    [_game syncInputMode];
    NSTimeInterval now=CACurrentMediaTime();
    if(now>=_nextMemoryLog){
        log_memory("running");
        _nextMemoryLog=now+5;
    }
    uint32_t w,h;bl_ios_guest_size(&w,&h);
    CGRect bounds=self.view.bounds;
    CGFloat k=MIN(bounds.size.width/MAX(w,1),bounds.size.height/MAX(h,1));
    CGRect gameRect=CGRectMake((bounds.size.width-w*k)/2,(bounds.size.height-h*k)/2,w*k,h*k);
    if(!CGRectEqualToRect(_game.frame,gameRect)){
        _game.frame=gameRect;
        // UIKit can resize its backing layer when the view changes. Keep the
        // drawables at the guest resolution rather than the UIKit point size.
        ((CAMetalLayer*)_game.layer).drawableSize=CGSizeMake(w,h);
    }
    if(CGRectEqualToRect(_controlBounds,bounds))return;
    _controlBounds=bounds;_controls.frame=bounds;
    static const int positions[][2]={{0,1},{1,0},{1,1},{2,1},{0,0},{1,0},{2,0},
        {0,1},{1,1},{2,1},{0,2},{1,2},{2,2},{0,3}};
    UIEdgeInsets insets=self.view.safeAreaInsets;
    CGFloat usableH=MAX(1,bounds.size.height-insets.top-insets.bottom);
    CGFloat pad=usableH<420?10:22,gap=usableH<420?4:6;
    CGFloat size=MAX(32,MIN(48,(usableH-2*pad-44)/5-gap));
    CGFloat leftEdge=insets.left+pad,rightEdge=bounds.size.width-insets.right-pad;
    CGFloat topEdge=insets.top+pad,bottomEdge=bounds.size.height-insets.bottom-pad;
    NSUInteger i=0;
    for(UIView *b in _controls.subviews){
        if(i==14){b.frame=CGRectMake(leftEdge,topEdge,64,36);i++;continue;}
        if(i==15){b.frame=CGRectMake(rightEdge-64,topEdge,64,36);i++;continue;}
        if(i==16){b.frame=CGRectMake(rightEdge-114,topEdge,44,36);i++;continue;}
        if(i>=17){b.frame=CGRectMake(rightEdge-(21-i)*(size+gap),bottomEdge-5*(size+gap),size,size);i++;continue;}
        BOOL left=i<4;
        CGFloat x=left?leftEdge:rightEdge-3*(size+gap);
        CGFloat y=bottomEdge-(left?2:4)*(size+gap);
        b.frame=CGRectMake(x+positions[i][0]*(size+gap),y+positions[i][1]*(size+gap),size,size);i++;
    }
}
- (void)viewDidLayoutSubviews { [super viewDidLayoutSubviews];[self relayout]; }
- (void)didReceiveMemoryWarning {
    [super didReceiveMemoryWarning];
    if(_started){bl_ios_memory_warning();log_memory("MEMORY WARNING");}
}
- (void)start {
    if(_started)return;
    NSString *docs=NSSearchPathForDirectoriesInDomains(NSDocumentDirectory,NSUserDomainMask,YES).firstObject;
    if(!docs){_status.text=@"Documents folder unavailable.";return;}
    NSString *log=[docs stringByAppendingPathComponent:@"vamplog.txt"];
    NSString *previous=[docs stringByAppendingPathComponent:@"vamplog.previous.txt"];
    if(bl_start_file_log(log.fileSystemRepresentation,previous.fileSystemRepresentation)!=0){
        _status.text=[NSString stringWithFormat:@"Cannot open vamplog.txt: %s",strerror(errno)];return;
    }
    NSSetUncaughtExceptionHandler(log_uncaught_exception);
    fprintf(stderr,"[ios] Bloodlines diagnostics v9 | %s | iPadOS %s | physical memory %llu MiB\n",
            NSDate.date.description.UTF8String,UIDevice.currentDevice.systemVersion.UTF8String,
            (unsigned long long)(NSProcessInfo.processInfo.physicalMemory>>20));
    log_memory("Start pressed");
    NSString *root=find_game_root(docs);
    if(!root){
        fprintf(stderr,"[ios] no Game or Games directory containing Vampire\n");
        _status.text=@"Game/Vampire not found. Copy game data into the Game folder in Files, then try again.";return;
    }
    int up=bl_game_up_status(root.fileSystemRepresentation);
    fprintf(stderr,"[ios] game root %s; Unofficial Patch %s\n",root.fileSystemRepresentation,
            up>0?"detected":up<0?"incomplete":"not found");
    NSString *data=[docs stringByAppendingPathComponent:@"Saves"];
    NSError *saveError=nil;
    if(![[NSFileManager defaultManager] createDirectoryAtPath:data withIntermediateDirectories:YES attributes:nil error:&saveError]){
        fprintf(stderr,"[ios] cannot create Saves: %s\n",saveError.localizedDescription.UTF8String ?: "(unknown)");
        _status.text=@"Cannot create Saves. See vamplog.txt.";return;
    }
    _started=YES;_launcher.hidden=YES;_status.hidden=YES;_start.hidden=YES;_audio.hidden=YES;_audioLabel.hidden=YES;_console.hidden=YES;_consoleLabel.hidden=YES;_fps.hidden=YES;_shareLog.hidden=YES;
    _game=[BLGameView new];_game.multipleTouchEnabled=YES;
    CAMetalLayer *layer=(CAMetalLayer*)_game.layer;layer.opaque=YES;layer.framebufferOnly=NO;layer.allowsNextDrawableTimeout=YES;layer.maximumDrawableCount=2;
    [self.view addSubview:_game];
    // Buttons are direct siblings: blank overlay regions must pass touches through to game.
    _controls=[BLControls new];[self.view addSubview:_controls];
    NSArray *labels=@[@"A",@"W",@"S",@"D",@"Use",@"Jump",@"Feed",@"Fire",@"Alt",@"Menu",@"Ctrl",@"Reload",@"Tab",@"Inv"];
    NSInteger ids[]={kVK_ANSI_A,kVK_ANSI_W,kVK_ANSI_S,kVK_ANSI_D,kVK_ANSI_E,kVK_Space,kVK_ANSI_F,1000,1001,kVK_Escape,kVK_Control,kVK_ANSI_R,kVK_Tab,kVK_ANSI_I};
    for(NSUInteger i=0;i<labels.count;i++){
        UIButton *button=[self control:labels[i] tag:ids[i]];
        button.hidden=i<4;[_controls addSubview:button];
    }
    UIButton *toggle=[UIButton buttonWithType:UIButtonTypeSystem];
    [toggle setTitle:@"WASD" forState:UIControlStateNormal];toggle.tintColor=UIColor.whiteColor;
    toggle.backgroundColor=[UIColor colorWithWhite:0 alpha:.55];toggle.layer.cornerRadius=9;toggle.alpha=.6;
    [toggle addTarget:self action:@selector(toggleWASD:) forControlEvents:UIControlEventTouchUpInside];
    [_controls addSubview:toggle];
    UIButton *keyboard=[UIButton buttonWithType:UIButtonTypeSystem];
    [keyboard setTitle:@"Keys" forState:UIControlStateNormal];keyboard.tintColor=UIColor.whiteColor;
    keyboard.accessibilityLabel=@"Show or hide iPad keyboard";
    keyboard.backgroundColor=[UIColor colorWithWhite:0 alpha:.55];keyboard.layer.cornerRadius=9;
    [keyboard addTarget:self action:@selector(keyboardToggle:) forControlEvents:UIControlEventTouchUpInside];
    [_controls addSubview:keyboard];
    UIButton *tilde=[self control:@"~" tag:kVK_ANSI_Grave];tilde.accessibilityLabel=@"Toggle developer console";[_controls addSubview:tilde];
    const NSInteger numericKeys[]={kVK_ANSI_1,kVK_ANSI_2,kVK_ANSI_3,kVK_ANSI_4};
    for(NSUInteger i=0;i<4;i++){
        UIButton *key=[self control:[NSString stringWithFormat:@"%lu",(unsigned long)i+1] tag:numericKeys[i]];
        [_controls addSubview:key];
    }
    fprintf(stderr,"[ios] attaching UIKit Metal layer\n");
    bl_ios_attach_layer(layer,(uint32_t)self.view.window.screen.maximumFramesPerSecond);
    [self relayout];
    _layoutTimer=[CADisplayLink displayLinkWithTarget:self selector:@selector(relayout)];[_layoutTimer addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    setenv("BL_DATA_DIR",data.fileSystemRepresentation,1);setenv("BL_WINDOW","1",1);setenv("BL_AUDIO",_audio.on?"1":"0",1);
    setenv("BL_IOS_NOSOUND",_audio.on?"0":"1",1);
    // Allow changing the engine heap hint without rebuilding or modifying saves.
    NSString *heapFile=[docs stringByAppendingPathComponent:@"heap-kib.txt"];
    NSString *heap=[NSString stringWithContentsOfFile:heapFile encoding:NSUTF8StringEncoding error:nil];
    NSInteger heapKiB=heap.integerValue;
    if(heapKiB<204800||heapKiB>524288)heapKiB=393216;
    char heapArg[32];snprintf(heapArg,sizeof heapArg,"%ld",(long)heapKiB);
    setenv("BL_IOS_HEAP_KIB",heapArg,1);
    setenv("BL_SKIP_INTRO","1",1);
    setenv("BL_SHADER_EARLY","0",1);setenv("BL_PREFETCH","0",1);
    setenv("BL_PACING","0",1);setenv("BL_ANISO","1",1);
    NSString *traceFile=[docs stringByAppendingPathComponent:@"verbose-log.txt"];
    BOOL verbose=[[NSFileManager defaultManager] fileExistsAtPath:traceFile];
    if(verbose){setenv("BL_HEAP_TRACE","1",1);setenv("BL_THREAD_TRACE","1",1);setenv("BL_PYTHON_TRACE","1",1);}
    else {unsetenv("BL_HEAP_TRACE");unsetenv("BL_THREAD_TRACE");unsetenv("BL_PYTHON_TRACE");}
    setenv("BL_LOADER_TRACE","1",1);
    setenv("BL_LONG_WAIT_TRACE","1",1);setenv("BL_TAA","0",1);
    setenv("BL_IOS_CONSOLE",_console.on?"1":"0",1);setenv("BL_FPS_MAX",_fps.selectedSegmentIndex==0?"30":"60",1);setenv("BL_UPSCALER","none",1);setenv("BL_UPSCALER_QUALITY","native",1);
    const char *off[]={"BL_BSP_ENHANCEMENTS","BL_LIGHTMAP_SMOOTH","BL_CHARLIGHT","BL_FRAMEGEN","BL_HDR","BL_DEEP_COLOR","BL_AO","BL_SSR","BL_GI","BL_SSIL","BL_SSS","BL_FOG","BL_SHADOWS","BL_UPSCALE","BL_REMODEL","BL_ROUND","BL_SKIN_DETAIL","BL_REBAKE","BL_FULL_TEXTURES","BL_DOF","BL_MBLUR","BL_WET","BL_MIST","BL_GLARE","BL_EXPOSURE","BL_BLOOM","BL_SHARPEN","BL_COMPASS","BL_PBR","BL_DETAIL","BL_CLOTH_DETAIL","BL_RAW_MOUSE","BL_PROP_SHADOWS","BL_CONTACT","BL_PCSS","BL_HAIR_MESH"};
    for(unsigned i=0;i<sizeof off/sizeof off[0];i++)setenv(off[i],"0",1);
    fprintf(stderr,"[ios] safe startup; sound %s, intro movies skipped\n",_audio.on?"enabled":"disabled");
    void (^completion)(int)=^(int rc){
        [self->_game closeKeyboard];[self->_game resetInput];self->_game.hidden=YES;self->_controls.hidden=YES;
        [self->_layoutTimer invalidate];self->_launcher.hidden=NO;self->_status.hidden=NO;self->_shareLog.hidden=NO;self->_status.text=[NSString stringWithFormat:@"Runtime finished (%d). Relaunch the app to restart.",rc];
    };
    void *session=(__bridge_retained void*)@{@"root":root,@"completion":[completion copy]};
    pthread_attr_t attr;pthread_attr_init(&attr);pthread_attr_setstacksize(&attr,8u<<20);
    pthread_attr_setdetachstate(&attr,PTHREAD_CREATE_DETACHED);
    fprintf(stderr,"[ios] creating game pthread\n");
    pthread_t thread;int err=pthread_create(&thread,&attr,game_worker,session);pthread_attr_destroy(&attr);
    if(err){fprintf(stderr,"[ios] pthread_create failed: %d\n",err);CFBridgingRelease(session);completion(err);}
}
@end

@implementation BLControls
- (UIView*)hitTest:(CGPoint)p withEvent:(UIEvent*)event { UIView *v=[super hitTest:p withEvent:event];return v==self?nil:v; }
@end

@interface BLSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic,strong) UIWindow *window;
@end
@implementation BLSceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    (void)session;(void)options;
    if(![scene isKindOfClass:UIWindowScene.class])return;
    self.window=[[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.rootViewController=[BLController new];[self.window makeKeyAndVisible];
}
- (void)sceneWillResignActive:(UIScene*)scene { (void)scene;bl_ios_set_active(0);[(BLController*)self.window.rootViewController sceneResign]; }
- (void)sceneDidBecomeActive:(UIScene*)scene { (void)scene;[(BLController*)self.window.rootViewController sceneResume];bl_ios_set_active(1); }
@end
@interface BLAppDelegate : UIResponder <UIApplicationDelegate> @end
@implementation BLAppDelegate
- (BOOL)application:(UIApplication*)app didFinishLaunchingWithOptions:(NSDictionary*)options {
    (void)options; app.idleTimerDisabled=YES; return YES;
}
@end
int main(int argc,char **argv) {
    @autoreleasepool { return UIApplicationMain(argc,argv,nil,NSStringFromClass(BLAppDelegate.class)); }
}
