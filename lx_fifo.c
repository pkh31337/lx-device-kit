// SPDX-License-Identifier: Apache-2.0
#include "lx_fifo.h"
#include <string.h>

bool lx_fifo_init(lx_fifo *q,void *memory,size_t bytes,uint32_t stride)
{
    if (!q || !memory || !stride || bytes/stride<2 || bytes/stride>UINT32_MAX) return false;
    *q=(lx_fifo){.data=memory,.count=(uint32_t)(bytes/stride),.stride=stride};
    return true;
}

static uint32_t next(const lx_fifo *q,uint32_t i)
{
    return i+1==q->count?0:i+1;
}

bool lx_fifo_put(lx_fifo *q,const void *block,size_t size)
{
    if (!block || !q || size!=q->stride || !q->data) return false;
    uint32_t head=__atomic_load_n(&q->head,__ATOMIC_RELAXED),n=next(q,head);
    if (n==__atomic_load_n(&q->tail,__ATOMIC_ACQUIRE)) return false;
    memcpy(q->data+(size_t)head*q->stride,block,size);
    __atomic_store_n(&q->head,n,__ATOMIC_RELEASE);
    return true;
}

const uint8_t *lx_fifo_first(lx_fifo *q)
{
    if (!q || !q->data) return NULL;
    uint32_t i=__atomic_load_n(&q->tail,__ATOMIC_RELAXED);
    if (i==__atomic_load_n(&q->head,__ATOMIC_ACQUIRE)) return NULL;
    return q->data+(size_t)i*q->stride;
}

bool lx_fifo_remove(lx_fifo *q)
{
    if (!lx_fifo_first(q)) return false;
    uint32_t i=__atomic_load_n(&q->tail,__ATOMIC_RELAXED);
    __atomic_store_n(&q->tail,next(q,i),__ATOMIC_RELEASE);
    return true;
}
