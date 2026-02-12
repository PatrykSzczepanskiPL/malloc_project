#include <stdio.h>
#include "heap.h"

/*#include "tested_declarations.h"
#include "rdebug.h"*/
int main() {
    heap_setup();
    heap_malloc(0);
    heap_calloc(0, 0);
    heap_realloc(NULL, 0);
    heap_malloc_aligned(0);
    heap_calloc_aligned(0,0);
    heap_realloc_aligned(NULL,0);
    heap_free(NULL);
    heap_get_largest_used_block_size();
    get_pointer_type(NULL);
    heap_validate();
    heap_clean();
    printf("Hello, World!\n");
    return 0;
}


