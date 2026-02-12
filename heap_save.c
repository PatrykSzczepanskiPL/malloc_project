//
// Created by root on 10/29/25.
//


#include "heap.h"

#include <string.h>
#include <stdio.h>
#include "tested_declarations.h"
#include "rdebug.h"

#define FENCE_SIZE 16LLU
#define CHUNK_SIZE ((size_t)sizeof(memory_chunk_t))
#define FENCE_HEAD_PATTERN "LASCIATEOGNISPER"
#define FENCE_TAIL_PATTERN "ANZAVOICHENTRATE"



typedef enum status_t{
    OCCUPIED,
    FREE
}status_t;

typedef struct memory_chunk_t {
    struct memory_chunk_t *prev;
    struct memory_chunk_t *next;
    size_t size;
    status_t status;
    uint64_t check_sum;
}memory_chunk_t;


typedef struct memory_manager_t {
    void *start;
    memory_chunk_t *first_chunk;
} memory_manager_t;

memory_manager_t memory_manager;


void set_fences(memory_chunk_t * chunk_ptr){
    if(!chunk_ptr){
        return;
    }

    memcpy((void *)((uint8_t*)chunk_ptr + CHUNK_SIZE),FENCE_HEAD_PATTERN,FENCE_SIZE);
    memcpy((void *)((uint8_t*)chunk_ptr + CHUNK_SIZE + FENCE_SIZE + chunk_ptr->size),FENCE_TAIL_PATTERN,FENCE_SIZE);
}
//sprawdzenie płotkow w zajętym obszarze pamieci
int check_fances(memory_chunk_t * chunk_ptr){
    if(!chunk_ptr){
        return -1;
    }

    if(memcmp((void *)((intptr_t)chunk_ptr + CHUNK_SIZE),FENCE_HEAD_PATTERN,FENCE_SIZE) !=0){
        return 1;
    };
    if(memcmp((void *)((intptr_t)chunk_ptr + CHUNK_SIZE + FENCE_SIZE + chunk_ptr->size),FENCE_TAIL_PATTERN,FENCE_SIZE) != 0){
        return 2;
    }

    return 0;
}
//ile stron potrzeba do zaalokowania
int cal_pages_amount(size_t size){
    if (size == 0) {
        return 0;
    }
    return (int)((size - 1) / PAGE_SIZE) + 1;

}

//enerowanie sumy kontrolnej do struktur kontrolnych
uint64_t generate_check_sum(const memory_chunk_t * chunk){

    memory_chunk_t temp_chunk;
    memcpy(&temp_chunk, chunk, sizeof(memory_chunk_t));

    temp_chunk.check_sum = 0;

    uint64_t sum = 5381;
    const unsigned char* p = (const unsigned char*)&temp_chunk;

    for (size_t i = 0; i < CHUNK_SIZE; ++i) {
        sum = ((sum << 5) + sum) + *(p+i);
    }
    sum ^= 0xFFFFEF12345678FF;

    return sum;
}

//inicjalizacja stery
int heap_setup(void) {
    memory_manager.start = custom_sbrk(0);
    if (!memory_manager.start) return -1;
    memory_manager.first_chunk = NULL;
    return 0;
}

//czyszczenie sterty, czyszczenie pamięci i usuwanie całej zajętej pamięci
void heap_clean(void) {
    memset(memory_manager.start,0,custom_sbrk_get_reserved_memory());
    custom_sbrk(-(uint64_t)custom_sbrk_get_reserved_memory());
    memory_manager.start = NULL;
    memory_manager.first_chunk = NULL;
}

//alokacja pamięci
void *heap_malloc(size_t size) {
    if(size <1){
        return NULL;
    }

    //walidacja przygotowaną funkcją
    if(heap_validate() != 0 ) return NULL;
    //jest pierwszym chunkiem

    size_t user_request_with_control_block = CHUNK_SIZE + 2 * FENCE_SIZE + size;

    if(!memory_manager.first_chunk){
        int pages_count = cal_pages_amount(user_request_with_control_block);
        if((void *)-1 == custom_sbrk(pages_count*PAGE_SIZE)) return NULL;
        memory_manager.first_chunk = memory_manager.start;
        memory_chunk_t * temp_chunk = memory_manager.first_chunk;
        temp_chunk->size = size;
        temp_chunk->next = NULL;
        temp_chunk->prev = NULL;
        temp_chunk->status = OCCUPIED;
        temp_chunk->check_sum = generate_check_sum(temp_chunk);
        set_fences(temp_chunk);
        return (void *)((intptr_t)temp_chunk + FENCE_SIZE + CHUNK_SIZE);
    }

    //wyszukiwanie pierwszego wolnego
    memory_chunk_t *temp_chunk = memory_manager.start;
    while(temp_chunk->next){
        //znalazł jakiś wolny
        if(temp_chunk->status == FREE){
            //jest w nim wystarczająco wolo miejsca
            if(temp_chunk->size >= user_request_with_control_block - CHUNK_SIZE){
                temp_chunk->size = size;
                temp_chunk->status = OCCUPIED;
                temp_chunk->check_sum = generate_check_sum(temp_chunk);
                set_fences(temp_chunk);
                return (void *)((intptr_t)temp_chunk + FENCE_SIZE + CHUNK_SIZE);
            }
        }
        //uda się go zmieścić pomiędzy dwa bloki

        else if ((size_t)((intptr_t)temp_chunk->next - (intptr_t)temp_chunk - CHUNK_SIZE - temp_chunk->size - 2 * FENCE_SIZE) >= user_request_with_control_block) {
            //przepisanie wskaznikow
            memory_chunk_t * temp_struct = (memory_chunk_t *)((intptr_t)(temp_chunk) + CHUNK_SIZE + temp_chunk->size + 2* FENCE_SIZE);
            temp_struct->next = temp_chunk->next;
            temp_struct->prev = temp_chunk;
            temp_struct->next->prev = temp_struct;
            temp_struct->prev->next = temp_struct;
            temp_struct->size = size;
            temp_struct->status = OCCUPIED;

            //ponowne liczenie struktur kontrolnych
            temp_struct->next->check_sum = generate_check_sum(temp_struct->next);
            temp_struct->prev->check_sum = generate_check_sum(temp_struct->prev);
            temp_struct->check_sum = generate_check_sum(temp_struct);
            set_fences(temp_struct);

            return (void *)((intptr_t)temp_struct + FENCE_SIZE + CHUNK_SIZE);
        }
        temp_chunk = temp_chunk->next;
    }

    //nie znalazl zadnego bloku sprawdza czy wystarczy miejsca lub rozszerza sterte

    size_t remaining_size = (size_t)((intptr_t)custom_sbrk(0) - (intptr_t)temp_chunk - CHUNK_SIZE - temp_chunk->size - 2*FENCE_SIZE);
    intptr_t needed_size = (intptr_t)user_request_with_control_block - (intptr_t)remaining_size;


    if(needed_size > 0){
        int pages_count = cal_pages_amount(needed_size);
        if((void *)-1 == custom_sbrk(pages_count*PAGE_SIZE)) return NULL;
    }

    struct memory_chunk_t * temp_struct = (struct memory_chunk_t *) ((intptr_t) temp_chunk + temp_chunk->size + CHUNK_SIZE + 2 * FENCE_SIZE);
    temp_struct->prev = temp_chunk;
    temp_struct->next = NULL;
    temp_struct->prev->next = temp_struct;
    temp_struct->status = OCCUPIED;
    temp_struct->size = size;


    temp_struct->prev->check_sum = generate_check_sum(temp_struct->prev);
    temp_struct->check_sum = generate_check_sum(temp_struct);

    set_fences(temp_struct);
    return (void *)((intptr_t)temp_struct + FENCE_SIZE + CHUNK_SIZE);

}


void *heap_calloc(size_t number, size_t size) {
    if(number < 1 || size <1){
        return NULL;
    }
    memory_chunk_t * temp_chunk = NULL;
    if((temp_chunk = heap_malloc(number*size)) == NULL){
        return NULL;
    }
    memset((void *)temp_chunk,0,number*size);
    return temp_chunk;
}

void *heap_realloc(void *memblock, size_t count) {
    if(count == 0){
        heap_free(memblock);
        return NULL;
    }
    if(!memblock){
        return heap_malloc(count);
    }
    if(get_pointer_type(memblock) != pointer_valid){
        return NULL;
    }

    memory_chunk_t * temp_chunk = (memory_chunk_t*)((intptr_t)memblock - CHUNK_SIZE - FENCE_SIZE);
    if(temp_chunk->size == count){
        return memblock;
    }

    if(temp_chunk->size > count){
        temp_chunk->size = count;
        set_fences(temp_chunk);
        temp_chunk->check_sum = generate_check_sum(temp_chunk);
        return memblock;
    }

    //jest ostatnim blokiem
    if(!temp_chunk->next){
        size_t remaining_space = (size_t)((intptr_t) custom_sbrk(0) - (intptr_t)temp_chunk - 2*FENCE_SIZE - CHUNK_SIZE - temp_chunk->size);
        size_t real_need = count - temp_chunk->size;
        //jest wystarczajaco miejsca do rozszerzenia
        if(remaining_space >= real_need){
            temp_chunk->size = count;
            set_fences(temp_chunk);
            temp_chunk->check_sum = generate_check_sum(temp_chunk);
            return memblock;
        }else{
            int pages_count = cal_pages_amount(real_need);
            if((void *)-1 == custom_sbrk((intptr_t)(pages_count * PAGE_SIZE))) return NULL;
            temp_chunk->size = count;
            set_fences(temp_chunk);
            temp_chunk->check_sum = generate_check_sum(temp_chunk);
            return memblock;
        }
    }

    //nastepny jest wolny
    size_t total_available_size = 0;
    if(temp_chunk->next->status == FREE){
        total_available_size = (size_t)((intptr_t)temp_chunk->next - (intptr_t)temp_chunk + temp_chunk->next->size + CHUNK_SIZE - (CHUNK_SIZE + 2 * FENCE_SIZE));
        //wystarcza miejsca aby połączyć sąsiadujące A i B
        if(total_available_size >= count){
            temp_chunk->size = count;
            //jest wystarczajaco miejsca aby umiescic nowa strukture

            if(total_available_size - count > CHUNK_SIZE){
                memory_chunk_t * temp_struct = (memory_chunk_t * )((intptr_t)temp_chunk + temp_chunk->size + CHUNK_SIZE + 2*FENCE_SIZE);
                temp_struct->next = temp_chunk->next->next;
                temp_struct->prev = temp_chunk;
                temp_struct->next->prev = temp_struct;
                temp_struct->prev->next = temp_struct;
                temp_struct->size = total_available_size-count-CHUNK_SIZE;
                temp_struct->status = FREE;
                temp_struct->prev->check_sum = generate_check_sum(temp_struct->prev);
                temp_struct->next->check_sum = generate_check_sum(temp_struct->next);
                temp_struct->check_sum = generate_check_sum(temp_struct);
                set_fences(temp_chunk);
                return memblock;
            }

            //nie ma tyle miejsca
            temp_chunk->next = temp_chunk->next->next;
            if(temp_chunk->next){
            temp_chunk->next->prev = temp_chunk;
            }
            set_fences(temp_chunk);
            temp_chunk->check_sum = generate_check_sum(temp_chunk);
            temp_chunk->next->check_sum = generate_check_sum(temp_chunk->next);
            return memblock;
        }

    }

    //może są śmieci obok
    total_available_size = (size_t)((intptr_t)temp_chunk->next - (intptr_t)temp_chunk - CHUNK_SIZE - 2 * FENCE_SIZE);
    if(total_available_size >= count){
        temp_chunk->size = count;
        set_fences(temp_chunk);
        temp_chunk->check_sum = generate_check_sum(temp_chunk);
        return memblock;
    }

    memory_chunk_t * new_memoryblock = heap_malloc(count);
    if(!new_memoryblock){
        return NULL;
    }

    memcpy((uint8_t *)new_memoryblock, memblock, temp_chunk->size);

    heap_free(memblock);
    return new_memoryblock;
}

void heap_free(void *memblock) {
    if(heap_validate() != 0) return;
    if (pointer_valid != get_pointer_type(memblock)) { return; }
    memory_chunk_t *temp_chunk = (memory_chunk_t *)((intptr_t) memblock - CHUNK_SIZE - FENCE_SIZE);
    if(temp_chunk->status == FREE){
        return;
    }
    temp_chunk->size +=2*FENCE_SIZE;
    temp_chunk->status = FREE;

    //scala z poprzednim
    if (temp_chunk->prev && temp_chunk->prev->status == FREE) {
        temp_chunk = temp_chunk->prev;
        temp_chunk->size += CHUNK_SIZE + temp_chunk->next->size;
        temp_chunk->next = temp_chunk->next->next;
        if (temp_chunk->next) {
            temp_chunk->next->prev = temp_chunk;
            temp_chunk->next->check_sum = generate_check_sum(temp_chunk->next);
        }
        temp_chunk->check_sum = generate_check_sum(temp_chunk);
    }

    //nie ma następnego, a jest poprzedni. {jest ostatnim blokiem}

    if (!temp_chunk->next && temp_chunk->prev) {
        //sprawdzenie czy mozna usunac cala strone
        intptr_t free_amount = (intptr_t)custom_sbrk(0) - (intptr_t)temp_chunk;
        int pages_count = (size_t)free_amount / PAGE_SIZE;
        if((void *)-1 == custom_sbrk(-(intptr_t)(pages_count * PAGE_SIZE))) return;
        temp_chunk->prev->next = NULL;
        temp_chunk->prev->check_sum = generate_check_sum(temp_chunk->prev);
        return;
    }


    temp_chunk->size = ((intptr_t) temp_chunk->next - (intptr_t)temp_chunk - CHUNK_SIZE);
    //scala z następnym i usuwa też jak cos jest pomiedzy blokami
    if (temp_chunk->next && temp_chunk->next->status == FREE) {
        temp_chunk->size += temp_chunk->next->size + CHUNK_SIZE;
        temp_chunk->next = temp_chunk->next->next;
        if (temp_chunk->next) {
            temp_chunk->next->prev = temp_chunk;
            temp_chunk->next->check_sum = generate_check_sum(temp_chunk->next);
        }
    }

    if (!temp_chunk->next && !temp_chunk->prev) {
        custom_sbrk(-(intptr_t) custom_sbrk_get_reserved_memory());
        memory_manager.first_chunk = NULL;
        return;
    }
    temp_chunk->check_sum = generate_check_sum(temp_chunk);
}

size_t heap_get_largest_used_block_size(void) {
    if(heap_validate()!=0) return 0;

    size_t max_size = 0;
    memory_chunk_t * temp_chunk = memory_manager.first_chunk;
    while(temp_chunk){
        if(temp_chunk->status == OCCUPIED && temp_chunk->size > max_size){
            max_size= temp_chunk->size;
        }
        temp_chunk = temp_chunk->next;
    }
    return max_size;
}


enum pointer_type_t get_pointer_type(const void *const pointer) {
    if (!pointer) return pointer_null;
    memory_chunk_t * temp_chunk = memory_manager.first_chunk;

    while(temp_chunk){

        if(temp_chunk->status == OCCUPIED){
            //sprawdzenie wogóle jest w obrębie danego bloku iterowanego
            if (!((intptr_t)pointer >= (intptr_t)temp_chunk && (intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + 2*FENCE_SIZE + temp_chunk->size))) {
                temp_chunk = temp_chunk->next;
                continue;
            }
        }else{
            if (!((intptr_t)pointer >= (intptr_t)temp_chunk && (intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + temp_chunk->size))) {
                temp_chunk = temp_chunk->next;
                continue;
            }
        }

        //jest w bloku kontrolnym
        if ((intptr_t)pointer >= (intptr_t)temp_chunk && (intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE)) {
            return pointer_control_block;
        }
        if (temp_chunk->status == FREE ) {
            //jest w dobrym miejscu pomiędzy płotaki, ale blok jest zwolniony
            return pointer_unallocated;
        }
        else {

            if ((intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + FENCE_SIZE) == (intptr_t)pointer) {
                return pointer_valid;
            }
            if (((intptr_t)pointer >= (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE)) &&
                ((intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + FENCE_SIZE)) || ((intptr_t)pointer >= (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + FENCE_SIZE + temp_chunk->size)) &&
                                                                                                    ((intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + 2*FENCE_SIZE+temp_chunk->size))) {
                return pointer_inside_fences;
            }
            if (((intptr_t)pointer > (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE+FENCE_SIZE)) &&
                ((intptr_t)pointer < (intptr_t)((intptr_t)temp_chunk + CHUNK_SIZE + FENCE_SIZE+temp_chunk->size))) {
                return pointer_inside_data_block;
            }
        }
    }

    return pointer_unallocated;
}


//tutaj cos pokombinować
int heap_validate(void) {
    //printf("walidacja\n");
    if (!memory_manager.start) { return 2; }
    memory_chunk_t *temp_chunk = memory_manager.first_chunk;
    if (!temp_chunk) { return 0; }
    if (temp_chunk->prev != NULL) { return 3; }
    const memory_chunk_t *chunk_prev = temp_chunk->prev;
    const char *const end_of_memory = custom_sbrk(0);
    while (temp_chunk) {
        if(temp_chunk->check_sum != generate_check_sum(temp_chunk)) { return 3; }
        if ((intptr_t)temp_chunk > (intptr_t)end_of_memory) { return 3; }
        if (temp_chunk->prev != chunk_prev) { return 3; }
        if (temp_chunk->status != OCCUPIED && temp_chunk->status != FREE) { return 3; }


        if (temp_chunk->status == FREE) {
            const intptr_t end_of_free_block = (intptr_t)temp_chunk + CHUNK_SIZE + temp_chunk->size;

            if (temp_chunk->next) { // Jeśli jest następny blok
                if (end_of_free_block > (intptr_t)temp_chunk->next) return 3;
            } else { // Jeśli to ostatni blok
                if (end_of_free_block > (intptr_t)end_of_memory) return 3;
            }

            chunk_prev = temp_chunk;
            temp_chunk = temp_chunk->next;
            continue;

        }else{

            int checker = check_fances(temp_chunk);
            if(checker != 0){
                return 1;
            }
        }



        chunk_prev = temp_chunk;
        temp_chunk = temp_chunk->next;
    }
    return 0;
}



