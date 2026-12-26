#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>
#include "bl_ios.h"
#include <stdatomic.h>
#include <stdio.h>

// Only this serial queue changes the session or RemoteIO instance. The real-time
// callback reads the atomic gate and never calls into AVAudioSession.
static dispatch_queue_t audio_queue;
static AudioUnit output;
static BOOL running, interrupted, observing;
static _Atomic int allowed;
static _Atomic int wanted=1;
static unsigned retry_generation;

static dispatch_queue_t audio_serial(void)
{
    static dispatch_once_t once;
    dispatch_once(&once,^{audio_queue=dispatch_queue_create("bl.audio.lifecycle",DISPATCH_QUEUE_SERIAL);});
    return audio_queue;
}
int bl_ios_audio_render_allowed(void){return allowed&&wanted&&bl_ios_guest_running();}

static void stop_output(void)
{
    allowed=0;
    retry_generation++;
    if(output&&running){
        OSStatus e=AudioOutputUnitStop(output);
        if(e)fprintf(stderr,"[audio] stop status %d\n",(int)e);
        running=NO;
    }
}
static void resume_output(unsigned attempts)
{
    if(!output||!wanted||interrupted)return;
    if(running){allowed=1;return;}
    @autoreleasepool {
        NSError *error=nil;
        AVAudioSession *session=AVAudioSession.sharedInstance;
        BOOL ok=[session setCategory:AVAudioSessionCategoryPlayback error:&error] &&
                [session setActive:YES error:&error];
        OSStatus status=ok?AudioOutputUnitStart(output):-1;
        if(!status){running=YES;allowed=1;fprintf(stderr,"[audio] RemoteIO running\n");return;}
        allowed=0;
        fprintf(stderr,"[audio] resume failed (%d): %s\n",(int)status,error.description.UTF8String ?: "(AudioUnit)");
        if(attempts<3){
            unsigned version=retry_generation;
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,250000000*(attempts+1)),audio_serial(),^{
                if(version==retry_generation)resume_output(attempts+1);
            });
        }
    }
}
static void observe_interruptions(void)
{
    if(observing)return;observing=YES;
    NSNotificationCenter *nc=NSNotificationCenter.defaultCenter;
    [nc addObserverForName:AVAudioSessionInterruptionNotification object:nil queue:nil usingBlock:^(NSNotification *note){
        BOOL began=[note.userInfo[AVAudioSessionInterruptionTypeKey] unsignedIntegerValue]==AVAudioSessionInterruptionTypeBegan;
        if(began)allowed=0;
        dispatch_async(audio_serial(),^{
            interrupted=began;
            if(began)stop_output();
            else resume_output(0);
        });
    }];
}
void bl_ios_audio_prepare(void)
{
    dispatch_sync(audio_serial(),^{
        observe_interruptions();
        NSError *error=nil;
        AVAudioSession *session=AVAudioSession.sharedInstance;
        if(![session setCategory:AVAudioSessionCategoryPlayback error:&error]||
           (wanted&&!interrupted&&![session setActive:YES error:&error]))
            fprintf(stderr,"[audio] prepare: %s\n",error.description.UTF8String ?: "(unknown)");
    });
}
void bl_ios_audio_attach_output(void *unit)
{
    dispatch_sync(audio_serial(),^{
        output=(AudioUnit)unit;observe_interruptions();
        resume_output(0);
    });
}
void bl_ios_audio_set_active(int active)
{
    wanted=!!active;
    if(!active)allowed=0;
    dispatch_async(audio_serial(),^{
        if(!active){
            stop_output();
            if(output){
                NSError *error=nil;
                if(![AVAudioSession.sharedInstance setActive:NO error:&error])
                    fprintf(stderr,"[audio] deactivate: %s\n",error.description.UTF8String ?: "(unknown)");
            }
        }else {interrupted=NO;resume_output(0);}
    });
}
