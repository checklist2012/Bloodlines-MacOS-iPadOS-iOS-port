#pragma once
#include <stdint.h>
#include <limits.h>

// Lock externally. Focus is kept separately so a burst of input cannot
// discard the only resume event (and leave presentation/audio paused).
enum { KEY, BUTTON, MOTION, POSITION, FOCUS, TEXT, RESET };
struct event { int type,a,b; };
#define BL_IOS_QUEUE_CAP 512
struct bl_ios_event_queue {
    struct event pending[BL_IOS_QUEUE_CAP];
    unsigned head,tail;
    int overflow,focus_pending,focus_value;
};
static inline int bl_ios_motion_sum(int a,int b)
{
    int64_t n=(int64_t)a+b;
    return n>INT_MAX?INT_MAX:n<INT_MIN?INT_MIN:(int)n;
}
static inline void bl_ios_queue_push(struct bl_ios_event_queue *q,int type,int a,int b)
{
    if(q->head!=q->tail){
        struct event *last=&q->pending[(q->head-1)%BL_IOS_QUEUE_CAP];
        if(type==POSITION&&last->type==POSITION){*last=(struct event){type,a,b};return;}
        if(type==MOTION&&last->type==MOTION){
            last->a=bl_ios_motion_sum(last->a,a);last->b=bl_ios_motion_sum(last->b,b);return;
        }
    }
    if(q->head-q->tail==BL_IOS_QUEUE_CAP){q->tail=q->head;q->overflow=1;}
    q->pending[q->head++%BL_IOS_QUEUE_CAP]=(struct event){type,a,b};
}
static inline void bl_ios_queue_focus(struct bl_ios_event_queue *q,int active)
{
    q->tail=q->head;q->overflow=1;
    q->focus_pending=1;q->focus_value=!!active;
}
static inline unsigned bl_ios_queue_drain(struct bl_ios_event_queue *q,
                                         struct event out[BL_IOS_QUEUE_CAP+1],int *lost)
{
    unsigned n=0,typed=0;
    *lost=q->overflow;q->overflow=0;
    if(q->focus_pending){out[n++]=(struct event){FOCUS,q->focus_value,0};q->focus_pending=0;}
    while(q->tail!=q->head){
        struct event e=q->pending[q->tail%BL_IOS_QUEUE_CAP];
        if(e.type==TEXT&&typed>=32)break;
        typed+=e.type==TEXT;out[n++]=e;q->tail++;
    }
    return n;
}
