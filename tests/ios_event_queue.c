#include "bl_ios_event_queue.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    struct bl_ios_event_queue q={0};
    struct event result[BL_IOS_QUEUE_CAP+1];
    int lost=0;
    bl_ios_queue_push(&q,MOTION,5,-2);
    bl_ios_queue_push(&q,MOTION,7,3);
    bl_ios_queue_push(&q,POSITION,10,20);
    bl_ios_queue_push(&q,POSITION,11,21);
    bl_ios_queue_push(&q,KEY,18,1);
    bl_ios_queue_push(&q,KEY,18,0);
    assert(bl_ios_queue_drain(&q,result,&lost)==4&&!lost);
    assert(result[0].a==12&&result[0].b==1);
    assert(result[1].a==11&&result[1].b==21);
    assert(result[2].b==1&&result[3].b==0);
    bl_ios_queue_focus(&q,0);
    bl_ios_queue_focus(&q,1);
    for(unsigned i=0;i<BL_IOS_QUEUE_CAP+1;i++)bl_ios_queue_push(&q,KEY,18,i%2);
    assert(bl_ios_queue_drain(&q,result,&lost)==2&&lost);
    assert(result[0].type==FOCUS&&result[0].a==1);
    for(unsigned i=0;i<40;i++)bl_ios_queue_push(&q,TEXT,'1',0);
    assert(bl_ios_queue_drain(&q,result,&lost)==32);
    assert(bl_ios_queue_drain(&q,result,&lost)==8);
    assert(bl_ios_motion_sum(INT_MAX,1)==INT_MAX);
    assert(bl_ios_motion_sum(INT_MIN,-1)==INT_MIN);
    puts("iOS input queue: OK");
    return 0;
}
