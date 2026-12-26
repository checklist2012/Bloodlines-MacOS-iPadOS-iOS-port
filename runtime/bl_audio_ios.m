#import <AVFoundation/AVFoundation.h>
#include "bl_ios.h"
#include <stdio.h>
void bl_ios_audio_session_start(void) {
    fprintf(stderr,"[audio] activating AVAudioSession\n");
    NSError *error=nil;
    AVAudioSession *session=AVAudioSession.sharedInstance;
    if(![session setCategory:AVAudioSessionCategoryPlayback error:&error] ||
       ![session setActive:YES error:&error]) fprintf(stderr,"[audio] AVAudioSession failed: %s\n",error.description.UTF8String ?: "(unknown)");
    else fprintf(stderr,"[audio] AVAudioSession active\n");
}
