/* SDK declarations of the AR and ARQ libraries. The decomp has no shared header for them yet: each
 * caller declares its own prototype and request layout, several with 32-bit main-memory addresses
 * (docs/DECOMP_REQUESTS, ARAM entry). These are the declarations that request proposes: the SDK's
 * types, with main-memory addresses as uptr, so that a host pointer survives on LP64 and MWCC keeps
 * the retail 0x20-byte request. */
#ifndef FZGX_AR_SDK_H
#define FZGX_AR_SDK_H

#include <types.h>

enum { ARAM_DIR_MRAM_TO_ARAM = 0, ARAM_DIR_ARAM_TO_MRAM = 1 };
enum { ARQ_TYPE_MRAM_TO_ARAM = 0, ARQ_TYPE_ARAM_TO_MRAM = 1 };
enum { ARQ_PRIORITY_LOW = 0, ARQ_PRIORITY_HIGH = 1 };

typedef void (*ARQCallback)(uptr pointerToARQRequest);

typedef struct ARQRequest {
    struct ARQRequest *next;
    u32 owner;
    u32 type;
    u32 priority;
    uptr source;        /* main memory (host pointer) or ARAM offset, depending on type */
    uptr dest;
    u32 length;
    ARQCallback callback;
} ARQRequest;

u32 ARInit(u32 *stack_index_addr, u32 num_entries);
u32 ARAlloc(u32 length);
u32 ARFree(u32 *length);
u32 ARGetDMAStatus(void);
void ARStartDMA(u32 type, uptr mainmem_addr, u32 aram_addr, u32 length);

void ARQInit(void);
void ARQPostRequest(ARQRequest *request, u32 owner, u32 type, u32 priority, uptr source, uptr dest,
                    u32 length, ARQCallback callback);

/* ARQSetChunkSize / ARQGetChunkSize: the game calls them by address. */
#define ARQSetChunkSize fn_800206FC
#define ARQGetChunkSize fn_8002071C
void ARQSetChunkSize(u32 size);
u32 ARQGetChunkSize(void);

#endif
