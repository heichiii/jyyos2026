#include <mymalloc.h>

// The local freestanding link check provides no VM implementation.
#ifdef FREESTANDING
#pragma weak vmalloc
#pragma weak vmfree
#endif

enum { PAGE_SIZE = 4096 };
static const size_t block_sizes[] = {8, 16, 32, 64, 128, 256, 512, 1024, 2048};
#define CLASS_COUNT (sizeof(block_sizes) / sizeof(block_sizes[0]))

typedef struct FreeBlock {
    struct FreeBlock *next;
} FreeBlock;

typedef struct Slab {
    struct Slab *prev, *next;
    FreeBlock *free_list;
    unsigned free_count;
    unsigned class_id;
} Slab;

// Only slabs with available blocks are linked.
static Slab *heads[CLASS_COUNT];
static spinlock_t locks[CLASS_COUNT];

// Reserve at least the first block, extending it for small size classes.
static size_t header_size(size_t block_size) {
    return block_size < sizeof(Slab) ? sizeof(Slab) : block_size;
}

static void insert_slab(Slab *slab) {
    Slab **head = &heads[slab->class_id];
    slab->prev = NULL;
    slab->next = *head;
    if (*head) {
        (*head)->prev = slab;
    }
    *head = slab;
}

static void remove_slab(Slab *slab) {
    if (slab->prev) {
        slab->prev->next = slab->next;
    } else {
        heads[slab->class_id] = slab->next;
    }
    if (slab->next) {
        slab->next->prev = slab->prev;
    }
}

static Slab *new_slab(unsigned id) {
    Slab *slab = vmalloc(NULL, PAGE_SIZE);
    if (!slab) {
        return NULL;
    }

    size_t size = block_sizes[id];
    slab->class_id = id;
    slab->free_count = 0;
    slab->free_list = NULL;
    for (size_t end = PAGE_SIZE; end >= header_size(size) + size; end -= size) {
        FreeBlock *block = (FreeBlock *)((char *)slab + end - size);
        block->next = slab->free_list;
        slab->free_list = block;
        slab->free_count++;
    }
    insert_slab(slab);
    return slab;
}

void *mymalloc(size_t size) {
    unsigned id = 0;
    while (id < CLASS_COUNT && block_sizes[id] < size) {
        id++;
    }
    if (size == 0 || id == CLASS_COUNT) {
        return NULL;
    }

    spin_lock(&locks[id]);
    Slab *slab = heads[id];
    if (!slab) {
        slab = new_slab(id);
        if (!slab) {
            spin_unlock(&locks[id]);
            return NULL;
        }
    }

    FreeBlock *block = slab->free_list;
    slab->free_list = block->next;
    if (--slab->free_count == 0) {
        remove_slab(slab);
    }
    spin_unlock(&locks[id]);
    return block;
}

void myfree(void *ptr) {
    if (!ptr) {
        return;
    }
    Slab *slab = (Slab *)((uintptr_t)ptr & ~(uintptr_t)(PAGE_SIZE - 1));
    unsigned id = slab->class_id;
    size_t size = block_sizes[id];

    spin_lock(&locks[id]);
    FreeBlock *block = ptr;
    block->next = slab->free_list;
    slab->free_list = block;
    if (slab->free_count++ == 0) {
        insert_slab(slab);
    }

    // Cache an empty page only if no other page has free blocks.
    size_t capacity = (PAGE_SIZE - header_size(size)) / size;
    if (slab->free_count == capacity && (slab->prev || slab->next)) {
        remove_slab(slab);
        spin_unlock(&locks[id]);
        vmfree(slab, PAGE_SIZE);
        return;
    }
    spin_unlock(&locks[id]);
}
