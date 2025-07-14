/* 
 * diskinfo program
 * CSC 360, Summer 2025
 *
 * A program that displays information about the file system. 
 */

/*--------------------------------------- Libararies ---------------------------------------*/

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <time.h>
#include <ctype.h>
#include <stdint.h>
#include <endian.h>

/*--------------------------------------- Constants ---------------------------------------*/

#define FAT_ENTRY_SIZE 4

/*--------------------------------------- Structs ---------------------------------------*/

// Super block
struct __attribute__((__packed__)) superblock_t {
    uint8_t  fs_id[8];
    uint16_t block_size;
    uint32_t file_system_block_count;
    uint32_t fat_start_block;
    uint32_t fat_block_count;
    uint32_t root_dir_start_block;
    uint32_t root_dir_block_count;
};

// Time and date entry
struct __attribute__((__packed__)) dir_entry_timedate_t {
    uint16_t year;
    uint8_t  month;
    uint8_t  day;
    uint8_t  hour;
    uint8_t  minute;
    uint8_t  second;
};

// Directory entry
struct __attribute__((__packed__)) dir_entry_t {
    uint8_t                   status;
    uint32_t                  starting_block;
    uint32_t                  block_count;
    uint32_t                  size;
    struct dir_entry_timedate_t create_time;
    struct dir_entry_timedate_t modify_time;
    uint8_t                   filename[31];
    uint8_t                   unused[6];
};

// Fat table
struct fat_table_t {
    int count_free;
    int count_reserved;
    int count_allocated; 
};

/*--------------------------------------- Main Functions ---------------------------------------*/

/*
* This method reads the file system superblock.
* @param file_ptr: Pointer to the file system image.
* @param superblock: Pointer to the superblock struct to store all relevant information.
* @return Nothing.
*/
void read_superblock(FILE *file_ptr, struct superblock_t *superblock) {
    /* Reads file system id */
    if (fread(superblock->fs_id, sizeof(uint8_t), 8, file_ptr) < 8) {
        printf("Failed to read file system id.\n");
        exit(EXIT_FAILURE);
    } 

    /* Reads file system block size and makes sure its value is read as big-endian */
    if (fread(&(superblock->block_size), sizeof(superblock->block_size), 1, file_ptr) == 0) {
        printf("Failed to read block_size.\n");
        exit(EXIT_FAILURE);
    }
    superblock->block_size = htobe16(superblock->block_size);

    /* Reads file system block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->file_system_block_count), sizeof(superblock->file_system_block_count), 1, file_ptr) == 0) {
        printf("Failed to read file_system_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->file_system_block_count = htobe32(superblock->file_system_block_count);

    /* Reads file system fat start block and makes sure its value is read as big-endian */
    if (fread(&(superblock->fat_start_block), sizeof(superblock->fat_start_block), 1, file_ptr) == 0) {
        printf("Failed to read fat_start_block.\n");
        exit(EXIT_FAILURE);
    }
    superblock->fat_start_block = htobe32(superblock->fat_start_block);

    /* Reads file system fat block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->fat_block_count), sizeof(superblock->fat_block_count), 1, file_ptr) == 0) {
        printf("Failed to read fat_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->fat_block_count = htobe32(superblock->fat_block_count);

    /* Reads file system root directory start block and makes sure its value is read as big-endian */
    if (fread(&(superblock->root_dir_start_block), sizeof(superblock->root_dir_start_block), 1, file_ptr) == 0) {
        printf("Failed to read root_dir_start_block.\n");
        exit(EXIT_FAILURE);
    }
    superblock->root_dir_start_block = htobe32(superblock->root_dir_start_block);

    /* Reads file system root directory block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->root_dir_block_count), sizeof(superblock->root_dir_block_count), 1, file_ptr) == 0) {
        printf("Failed to read root_dir_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->root_dir_block_count = htobe32(superblock->root_dir_block_count);
}

/*
* This method reads the fat table.
* @param file_ptr: Pointer to the file system image.
* @param fat_table: Pointer to the fat table struct to store the count of free, reserved, and allocated blocks.
* @param superblock: Pointer to the superblock struct to store all relevant information.
* @return Nothing.
*/
void read_fat_table(FILE *file_ptr, struct fat_table_t *fat_table, struct superblock_t *superblock) {
    /* For reading the fat enrty */
    u_int32_t buf = 0;

    /* Makes sure the file pointer is pointing to the start of the fat table */
    fseek(file_ptr, superblock->fat_start_block * superblock->block_size ,SEEK_SET);

    /* Reads 128 4 byte fat entries for as many fat table blocks are there */
    for (int i = 0; i < superblock->block_size * superblock->fat_block_count; i += FAT_ENTRY_SIZE) {
        if (fread(&buf, FAT_ENTRY_SIZE, 1, file_ptr) == 0) {
            printf("Failed to read fat entry.\n");
            exit(EXIT_FAILURE);
        }
        
        /* Makes sure its value is interpreted as big-endian. */
        buf = htobe32(buf);

        /* Interprets the fat entry */
        if (buf == 0) {
            fat_table->count_free ++;
        } else if (buf == 1) {
            fat_table->count_reserved ++;
        } else {
            fat_table->count_allocated ++;
        }
    }
}

/*
* This method displays displays information about the file system.
* @param fat_table: Pointer to the fat table struct to store the count of free, reserved, and allocated blocks.
* @param superblock: Pointer to the superblock struct to store all relevant information.
* @return Nothing.
*/
void show_disk_info(struct fat_table_t *fat_table, struct superblock_t *superblock) {
    printf("Super block information:\n");
    printf("Block size: %d\n", superblock->block_size);
    printf("Block count: %d\n", superblock->file_system_block_count);
    printf("FAT starts: %d\n", superblock->fat_start_block);
    printf("FAT blocks: %d\n", superblock->fat_block_count);
    printf("Root directory start: %d\n", superblock->root_dir_start_block);
    printf("Root directory blocks: %d\n\n", superblock->root_dir_block_count);
    
    printf("FAT information:\n");
    printf("Free Blocks: %d\n", fat_table->count_free);
    printf("Reserved Blocks: %d\n", fat_table->count_reserved);
    printf("Allocated Blocks: %d\n", fat_table->count_allocated);
}

int main(int argc, char *argv[]) { 
    char *file_name;
    FILE *file_ptr; 
    int file_len;
    struct superblock_t *superblock;
    struct fat_table_t *fat_table;

    /* Dynamically allocates the structs */
    if ((superblock = (struct superblock_t *) malloc(sizeof(struct superblock_t))) == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    if ((fat_table =  (struct fat_table_t *) malloc(sizeof(struct fat_table_t))) == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    /* Initializes counters */
    fat_table->count_free = 0;
    fat_table->count_reserved = 0;
    fat_table->count_allocated = 0;
    
    /* Checks if input file system image is provided and nothing more or less */
    if (argc != 2) {
        printf("Too many or too few arguments, use: ./diskinfo test.img\n");
        exit(EXIT_FAILURE);
    }

    file_name = argv[1];
    
    /* Opens the input file system image */
    if ((file_ptr = fopen(file_name, "rb")) == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }
    
    /* Extracts and outputs file system information */
    read_superblock(file_ptr, superblock);
    read_fat_table(file_ptr, fat_table, superblock);
    show_disk_info(fat_table, superblock);

    /* Frees dynamically allocated  structs */
    free(superblock);
    free(fat_table);
}