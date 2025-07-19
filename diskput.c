/* 
 * diskput program
 * CSC 360, Summer 2025
 *
 * A program that copies a file from the current directory in the host operating system into the file system image, at the root directory or a given sub-directory.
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
#define DIR_ENTRY_SIZE 64
#define FS_ID_LEN 8
#define FILENAME_LEN 31
#define UNUSED_LEN 6
#define FILE_HEX 3
#define DIRECTORY_HEX 5
#define END_VAL 0xffffffff
#define DIRECTORY_BLOCKS 8
#define UNUSED 0xff

/*--------------------------------------- Structs ---------------------------------------*/

// Super block
struct __attribute__((__packed__)) superblock_t {
    uint8_t  fs_id[FS_ID_LEN];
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
    uint8_t                   filename[FILENAME_LEN];
    uint8_t                   unused[UNUSED_LEN];
};

// Fat table
struct fat_table_t {
    int count_free;
    int count_reserved;
    int count_allocated; 
};

/*--------------------------------------- Helper Functions ---------------------------------------*/

/*
* This method frees a dynamically allocated array of dyanamically allocated char arrays. 
* @param array: a dyanmically allocated array of dyanamically allocated char arrays.
* @param size: size of the array.
* @return Nothing.
*/
void free_string_array(char **array, int size) {
    for (int i = 0; i <= size; i++) {
        free(array[i]);
    }
    free(array);
}

/*
* This method converts a directory entry status hex to a file type char representation. 
* @param hex: a directory entry status hex.
* @return char: file type char representation (F for file, D for directory, and 0 for empty).
*/
char hex_to_filetype(u_int8_t hex) {
    char filetype = 0;
    if (hex == FILE_HEX) {
        filetype = 'F';
    } else if (hex == DIRECTORY_HEX) {
        filetype = 'D';
    }
    return filetype;
}

/*
* This method converts a directory entry filename hex to its string representation. 
* @param hex: a directory entry filename hex.
* @return char: filename string representation.
*/
char *hex_to_filename(u_int8_t *hex) {
    /* Static so it doesn't it get deallocated when function returns. */
    /* Extra char for null termination. */
    static char filename[FILENAME_LEN + 1];
    
    /* Converts each byte to a corresponding ASCII char. */
    for (int i = 0; i < FILENAME_LEN; i++) {
        filename[i] = (char)hex[i];
    }
    /* Null terminates the string. */
    filename[FILENAME_LEN] = '\0';

    return filename;
}

/*
* This method converts a directory entry filename name to its hex representation. 
* @param hex: a bye array for storing the hex representation.
* @param filename: the filename string to be converted.
* @return Nothing.
*/
void filename_to_hex(u_int8_t *hex, char *filename) {
    // Converts each ASCII char to a corresponding byte
    for (size_t i = 0; i <  strlen(filename); i++) {
        hex[i] = (uint8_t)filename[i];  
    }
    // Pads with 0s if needed
    for (size_t i =  strlen(filename); i < FILENAME_LEN; i++) {
        hex[i] = 0;  
    }
}

/*
* This method calculates the size (in bytes) of the given file. 
* @param fp: pointer to the file of interest.
* @return u_int32_t: number of bytes needed to store the file.
*/
u_int32_t get_file_size(FILE *fp) {
    u_int32_t size;
    /* Stores the initial position of the file pointer */
    long curr = ftell(fp); 
    /* Moves the pointer to the end of the file and gets its position for the size  */
    fseek(fp, 0, SEEK_END);
    size = (u_int32_t)ftell(fp);
    /* Move the pointer back to the initial position */
    fseek(fp, curr, SEEK_SET);
    return size;
}

/*
* This method gets the current time and return it in a tm struct. 
* @param Nothing.
* @return struct tm: current time
*/
struct tm get_time() {
    time_t now;
    struct tm current_time;

    /* Gets current time */
    time(&now);
    current_time = *localtime(&now);

    /* Offsets to correct formatting */
    current_time.tm_year = current_time.tm_year + 1900;
    current_time.tm_mon =  current_time.tm_mon + 1;

    return current_time;
}

/*
* This method populates a dir_entry_timedate struct using information reading from a directory entry. 
* @param file_ptr: file pointer currently poiting to either create or modify time information in the directory entry.
* @param dir_entry_timedate: the dir_entry_timedate sturct to be populated with information.
* @return Nothing.
*/
void populate_timedate(FILE *file_ptr, struct dir_entry_timedate_t *dir_entry_timedate) {
    /* Reads year and makes sure its value is read as big-endian */
    if (fread(&(dir_entry_timedate->year), sizeof(dir_entry_timedate->year), 1, file_ptr) == 0) {
            printf("Failed to read root directory entry creation year.\n");
            exit(EXIT_FAILURE);
    }
    dir_entry_timedate->year = be16toh(dir_entry_timedate->year);

    /* Reads month */
    if (fread(&(dir_entry_timedate->month), sizeof(dir_entry_timedate->month), 1, file_ptr) == 0) {
        printf("Failed to read directory entry timdate month.\n");
        exit(EXIT_FAILURE);
    }

    /* Reads day */
    if (fread(&(dir_entry_timedate->day), sizeof(dir_entry_timedate->day), 1, file_ptr) == 0) {
        printf("Failed to read directory entry timdate day.\n");
        exit(EXIT_FAILURE);
    }

    /* Reads hour */
    if (fread(&(dir_entry_timedate->hour), sizeof(dir_entry_timedate->hour), 1, file_ptr) == 0) {
        printf("Failed to read directory entry timdate hour.\n");
        exit(EXIT_FAILURE);
    }
    
    /* Reads minute */
    if (fread(&(dir_entry_timedate->minute), sizeof(dir_entry_timedate->minute), 1, file_ptr) == 0) {
        printf("Failed to read directory entry timdate minute.\n");
        exit(EXIT_FAILURE);
    }

    /* Reads second */
    if (fread(&(dir_entry_timedate->second), sizeof(dir_entry_timedate->second), 1, file_ptr) == 0) {
        printf("Failed to read directory entry timdate second.\n");
        exit(EXIT_FAILURE);
    }
}

/*
* This method checks if the file exists in the given directory or not.
* @param filename: filename of the file being searched for.
* @param dir: array of directory entries for the directory being searched.
* @param dir_block_count: number of blocks used to store the directory being searched.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return int: 1 if file exists, otherwise 0;
*/
int is_file_in_directory(char *filename, struct dir_entry_t *dir, u_int32_t dir_block_count, struct superblock_t *superblock) {
    /* Goes through each directory entry of the directory (64 bytes each) until all the associated block are covered */
    for (int i = 0; (i * DIR_ENTRY_SIZE) < superblock->block_size * dir_block_count; i += 1) {

        /* Checks if there is an entry that is a file and and has the name of the file being searched for */
        if (strncmp(hex_to_filename(dir[i].filename), filename, FILENAME_LEN) == 0  
                && (strlen(hex_to_filename(dir[i].filename)) == strlen(filename)
                && (dir[i].status == FILE_HEX))) {
            
            return 1;
        }
    }

    return 0;
}

/*
* This method reads the FAT table and also returns the first free block.
* @param file_ptr: pointer to the file system image.
* @param fat_table: pointer to the fat table struct to store the count of free, reserved, and allocated blocks.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return u_int32_t: the first free block or 0 if not found.
*/
u_int32_t find_starting_block(FILE *file_ptr, struct fat_table_t *fat_table, struct superblock_t *superblock) {
    /* For reading the fat enrty */
    u_int32_t buf = 0;
    u_int32_t starting_block = 0;
    u_int32_t block_i = 0;
    int found = 0;

    /* Makes sure the file pointer is pointing to the start of the fat table */
    fseek(file_ptr, superblock->fat_start_block * superblock->block_size ,SEEK_SET);

    /* Reads 128 4 byte fat entries for as many fat table blocks are there */
    while ((block_i*FAT_ENTRY_SIZE) < superblock->block_size * superblock->fat_block_count && !found) {
        
        if (fread(&buf, FAT_ENTRY_SIZE, 1, file_ptr) == 0) {
            printf("Failed to read fat entry.\n");
            exit(EXIT_FAILURE);
        }
        
        /* Makes sure its value is interpreted as big-endian. */
        buf = be32toh(buf);
        /* Stores the first free entry and also keeps track of block statuses */
        if (buf == 0) {
            found = 1;
            fat_table->count_free ++;
            starting_block = block_i;
        } else if (buf == 1) {
            fat_table->count_reserved ++;
        } else {
            fat_table->count_allocated ++;
        }

        block_i ++;
    }
    return starting_block;
}

/*
* This method updates the FAT table to allocate blocks for a new file or directory.
* @param file_ptr: pointer to the file system image.
* @param starting_block: the starting free block to start allocating blocks.
* @param num_blocks: the number of blocks to be allocated.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return Nothing.
*/
void update_fat_table(FILE *file_ptr, u_int32_t starting_block, u_int32_t num_blocks, struct superblock_t *superblock) {
    u_int32_t buf;
    u_int32_t prev_free_block = starting_block;
    u_int32_t block_count = starting_block + 1;
    u_int32_t assigned_block_count = 0;

    /* If there is only one block to be allocated, moves to the starting block entry to allocate it (by setting it to 0xffffffff) */
    if (num_blocks == 1) {
        fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + ((starting_block) * FAT_ENTRY_SIZE), SEEK_SET);
    } 
    /* Otherwise, starts at the block entry after the starting block entry to look for the next free block */
    else {
        fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + ((starting_block + 1) * FAT_ENTRY_SIZE), SEEK_SET);
    }

    /* Allocates all blocks and chains their emtries except for the last one. */
    while (assigned_block_count < num_blocks - 1) {
        
        // Reads the FAT entry
        if (fread(&buf, FAT_ENTRY_SIZE, 1, file_ptr) == 0) {
            printf("Failed to read fat entry.\n");
            exit(EXIT_FAILURE);
        }

        /* Makes sure its value is interpreted as big-endian. */
        buf = be32toh(buf);

        /* If it's a free block */
        if (buf == 0) {
            u_int32_t entry_value = htobe32(block_count);
            /* Move the pointer to the previous free block entry and set this block's number as its entry */
            fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + (prev_free_block * FAT_ENTRY_SIZE), SEEK_SET);
            if (fwrite(&entry_value, sizeof(uint32_t), 1, file_ptr) == 0) {
                printf("Failed to update fat entry.\n");
                exit(EXIT_FAILURE);
            }
            /* Move to the pointer back to the current free block entry */
            fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + (block_count * FAT_ENTRY_SIZE), SEEK_SET);
            /* Keeps track of this free block for the next free block */
            prev_free_block = block_count;
            assigned_block_count ++;

        }
        block_count ++;
    }
    /* The last block entry to be allocated gets the ending value (0xffffffff) */
    block_count = END_VAL;
    if (fwrite(&block_count, sizeof(uint32_t), 1, file_ptr) == 0) {
        printf("Failed to update fat entry.\n");
        exit(EXIT_FAILURE);
    }
}

/*
* This method inserts and returns a directory entry in the given parent directory and allocates blocks for it in the FAT table.
* @param file_ptr: pointer to the file system image.
* @param parent_dir_starting_block: the starting block for the parent directory.
* @param num_blocks: the number of blocks to be allocated.
* @param num_parent_entries: the current number of directory entries in the parent directory.
* @param filename: name of the file or directory to be inserted as an entry.
* @param filetype: whether the entry is for a file or directory.
* @param filesize: size of the file or directory to be inserted as an entry.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return Nothing.
*/
struct dir_entry_t *create_directory_entry_and_allocate_blocks(FILE *file_ptr, u_int32_t parent_dir_starting_block, int num_parent_entries, char *filename, uint8_t filetype, u_int32_t filesize, u_int32_t num_blocks, struct superblock_t *superblock) {
    struct fat_table_t *fat_table;
    struct dir_entry_t *buf = NULL; /* Null in case there isn't enough space for the file/directory */
    struct dir_entry_timedate_t *time_buf;
    u_int32_t starting_block = 0; /* First free block to be allocated and it's 0 in case there is not enough space for the file/directory */
    struct tm time = get_time(); /* Gets the current time used to set creation and modification time in the entry */

    /* Dynamically allocaed the fat table sturct used to store the fat table stats */
    if ((fat_table =  (struct fat_table_t *) malloc(sizeof(struct fat_table_t))) == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    
    /* Proceeds to create the entry if there is a free block and there is enough space to store the file/directory  */
    if ((starting_block = find_starting_block(file_ptr, fat_table, superblock)) > 0 && fat_table->count_free >= num_blocks) {

        /* Allocates the blocks for the file/directory in the fat table */
        update_fat_table(file_ptr, starting_block, num_blocks, superblock);

        /* Moves the pointer to after the last directory entry in the parent directory */
        fseek(file_ptr, (parent_dir_starting_block * superblock->block_size) + num_parent_entries * DIR_ENTRY_SIZE, SEEK_SET);
        
        /* Dynamically allocates the sturcts for storing the directory entry, the creation time and the modify time.*/
        if ((buf = (struct dir_entry_t *) malloc(sizeof(struct dir_entry_t))) == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        if ((time_buf = (struct dir_entry_timedate_t *) malloc(sizeof(struct dir_entry_timedate_t))) == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        
        /* Builds the directory entry and ensures it's in big-endian */
        buf->status = filetype;
        buf->starting_block = htobe32(starting_block);
        buf->block_count = htobe32(num_blocks);
        buf->size = htobe32(filesize);
        time_buf->year = htobe16(time.tm_year);
        time_buf->month = time.tm_mon;
        time_buf->day = time.tm_mday;
        time_buf->hour = time.tm_hour;
        time_buf->minute = time.tm_min;
        time_buf->second = time.tm_sec;
        buf->create_time = *time_buf;
        buf->modify_time = *time_buf;
        filename_to_hex(buf->filename, filename);
        memset(buf->unused, UNUSED, UNUSED_LEN);
        
        /* Inserts the directory entry into the parent directory  */
        if (fwrite(buf, sizeof(*buf), 1, file_ptr) == 0) {
            printf("Failed to write directory entry.\n");
            exit(EXIT_FAILURE);
        }

        /* Ensures some of the big-endianess is reverted for the struct returned, so correct values are read in the code */
        buf->starting_block = starting_block;
        buf->block_count = num_blocks;
        buf->size = filesize;
        time_buf->year = time.tm_year;

        /* Frees the time buffer as its value is already copied */
        free(time_buf);
    }
    /* Frees the fat table struct as well since it's only used in this function */
    free(fat_table);
    return buf;
}


/*--------------------------------------- Main Functions ---------------------------------------*/

/*
* This method reads and stores an array of the path the user inputs.
* @param input: path user inputs.
* @param command: array used to store the tokenized sub-directories/files.
* @return int: number of sub-directories/files read.
*/
int read_path(char *input, char ***path) {
    char *token;
    char **temp_path;
    int num_tokens = 0;

    /* Dynamically allocates an array to store a single token path at first. */
    if ((*path = (char **)malloc(sizeof(char *))) == NULL) {
        perror("path malloc");
        exit(EXIT_FAILURE);
    }

    /* Tokenizes the user input by "/". */
    token = strtok(input, "/");
    while (token != NULL) {
        /* Dynamically allocates each token in the array */
        if (((*path)[num_tokens] = (char *)malloc((strlen(token) + 1) * sizeof(char))) == NULL) {
            /* Frees the array allocated so far if it fails. */
            free_string_array(*path, num_tokens);
            perror("path[num_tokens] malloc");
            exit(EXIT_FAILURE);
        }
        strncpy((*path)[num_tokens], token, strlen(token) + 1);
        num_tokens ++;
        /* Reallocates the array to store one more token or a NULL terminator. */
        /* Uses a temporary variable, so access to original array is not lost for freeing.*/
        if ((temp_path = (char **)realloc(*path, (num_tokens + 1) * sizeof(char *))) == NULL) {
            /* Frees the array allocated so far if it fails. */
            free_string_array(*path, num_tokens);
            perror("path realloc");
            exit(EXIT_FAILURE);
        }
        *path = temp_path;
        token = strtok(NULL, "/");
    }
    /* NULL terminates once all path token are read. */
    (*path)[num_tokens] = NULL;
    
    return num_tokens;
}


/*
* This method reads the file system superblock.
* @param file_ptr: pointer to the file system image.
* @param superblock: pointer to the superblock struct to store all relevant information.
* @return Nothing.
*/
void read_superblock(FILE *file_ptr, struct superblock_t *superblock) {
    /* Reads file system id */
    if (fread(superblock->fs_id, sizeof(uint8_t), FS_ID_LEN, file_ptr) < FS_ID_LEN) {
        printf("Failed to read file system id.\n");
        exit(EXIT_FAILURE);
    } 

    /* Reads file system block size and makes sure its value is read as big-endian */
    if (fread(&(superblock->block_size), sizeof(superblock->block_size), 1, file_ptr) == 0) {
        printf("Failed to read block_size.\n");
        exit(EXIT_FAILURE);
    }
    superblock->block_size = be16toh(superblock->block_size);

    /* Reads file system block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->file_system_block_count), sizeof(superblock->file_system_block_count), 1, file_ptr) == 0) {
        printf("Failed to read file_system_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->file_system_block_count = be32toh(superblock->file_system_block_count);

    /* Reads file system fat start block and makes sure its value is read as big-endian */
    if (fread(&(superblock->fat_start_block), sizeof(superblock->fat_start_block), 1, file_ptr) == 0) {
        printf("Failed to read fat_start_block.\n");
        exit(EXIT_FAILURE);
    }
    superblock->fat_start_block = be32toh(superblock->fat_start_block);

    /* Reads file system fat block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->fat_block_count), sizeof(superblock->fat_block_count), 1, file_ptr) == 0) {
        printf("Failed to read fat_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->fat_block_count = be32toh(superblock->fat_block_count);

    /* Reads file system root directory start block and makes sure its value is read as big-endian */
    if (fread(&(superblock->root_dir_start_block), sizeof(superblock->root_dir_start_block), 1, file_ptr) == 0) {
        printf("Failed to read root_dir_start_block.\n");
        exit(EXIT_FAILURE);
    }
    superblock->root_dir_start_block = be32toh(superblock->root_dir_start_block);

    /* Reads file system root directory block count and makes sure its value is read as big-endian */
    if (fread(&(superblock->root_dir_block_count), sizeof(superblock->root_dir_block_count), 1, file_ptr) == 0) {
        printf("Failed to read root_dir_block_count.\n");
        exit(EXIT_FAILURE);
    }
    superblock->root_dir_block_count = be32toh(superblock->root_dir_block_count);
}

/*
* This method reads all the directory entries in a directory.
* @param file_ptr: pointer to the file system image.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @param dir: array to store all the directory entries.
* @param block_start: block where the directory starts.
* @param block_count: number of blocks used to store the directory.
* @return int: number of non-empty directory entries read.
*/
int read_directory(FILE *file_ptr, struct superblock_t *superblock, struct dir_entry_t *dir, uint32_t block_start, uint32_t block_count) {
    fseek(file_ptr, block_start * superblock->block_size ,SEEK_SET);

    /* sturct buffers for each directory entry being read */
    struct dir_entry_t *buf;
    struct dir_entry_timedate_t *create_time_buf;
    struct dir_entry_timedate_t *modify_time_buf;

    int i = 0;
    int found_empty_entry = 0;
    /* Goes through each directory entry of the directory (64 bytes each) until all the associated block are covered or there are no more non-empty entries */
    while ((i * DIR_ENTRY_SIZE) < superblock->block_size * block_count && !found_empty_entry) {
        /* Dynamically allocates the sturcts for storing the directory entry, the creation time and the modify time.*/
        if ((buf = (struct dir_entry_t *) malloc(sizeof(struct dir_entry_t))) == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        if ((create_time_buf = (struct dir_entry_timedate_t *) malloc(sizeof(struct dir_entry_timedate_t))) == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        if ((modify_time_buf = (struct dir_entry_timedate_t *) malloc(sizeof(struct dir_entry_timedate_t))) == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }

        /* Reads directory entry status */
        if (fread(&(buf->status), sizeof(buf->status), 1, file_ptr) == 0) {
            printf("Failed to read directory entry status.\n");
            exit(EXIT_FAILURE);
        }

        /* Reads directory entry starting block and makes sure its value is read as big-endian */
        if (fread(&(buf->starting_block), sizeof(buf->starting_block), 1, file_ptr) == 0) {
            printf("Failed to read directory entry starting_block.\n");
            exit(EXIT_FAILURE);
        }
        buf->starting_block = be32toh(buf->starting_block);

        /* Reads directory entry block count and makes sure its value is read as big-endian */
        if (fread(&(buf->block_count), sizeof(buf->block_count), 1, file_ptr) == 0) {
            printf("Failed to read directory entry block_count.\n");
            exit(EXIT_FAILURE);
        }
        buf->block_count = be32toh(buf->block_count);

        /* Reads directory entry size and makes sure its value is read as big-endian */
        if (fread(&(buf->size), sizeof(buf->size), 1, file_ptr) == 0) {
            printf("Failed to read directory entry size.\n");
            exit(EXIT_FAILURE);
        }
        buf->size = be32toh(buf->size);

        /* Reads and populates structs for directory entry create and modify time */
        populate_timedate(file_ptr, create_time_buf);
        populate_timedate(file_ptr, modify_time_buf);
        buf->create_time = *create_time_buf;
        buf->modify_time = *modify_time_buf;

        /* Reads directory filename */
        if (fread(buf->filename, sizeof(uint8_t), FILENAME_LEN, file_ptr) < FILENAME_LEN) {
            printf("Failed to read directory entry filename.\n");
            exit(EXIT_FAILURE);
        } 

        /* Reads directory unused bytes */
        if (fread(buf->unused, sizeof(uint8_t), UNUSED_LEN, file_ptr) < UNUSED_LEN) {
            printf("Failed to read directory entry unused part.\n");
            exit(EXIT_FAILURE);
        } 
        
        /* Stores the value of the directory entry buffer in the array if it's not empty */
        if (buf->status > 0) {
             dir[i] = *buf;
             i ++;
        } else {
            found_empty_entry = 1;
        }

        /* Frees the buffers for the next directory entry */
        free(buf);
        free(create_time_buf);
        free(modify_time_buf);
    }
    return i;
}


/*
* This method recursively creates a path for the file in the file system with any new directories as needed.
* @param file_ptr: pointer to the file system image.
* @param path: array of sub-directories/files with the last element being the desired file to find.
* @param path_i: index of the directory/file from path in the current recusion step (initially 0).
* @param path_count: number of sub-directories/files in path.
* @param filesize: the size of the file (in bytes) to be added.
* @param parent_dir: array of directory entries for the parent directory being searched in the current recusion step (initially root directory).
* @param parent_dir_block_count: number of blocks used to store the parent directory being searched in the current recusion step.
* @param num_parent_entries: the number of directory entries in the parent directory.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return struct dir_entry_t *: directory entry for the new file, otherwise NULL if it failed.
*/
struct dir_entry_t *create_path(FILE *file_ptr, char **path, int path_i, int path_count, u_int32_t filesize, struct dir_entry_t *parent_dir, u_int32_t parent_dir_starting_block, u_int32_t parent_dir_block_count, int num_parent_entries, struct superblock_t *superblock) {
    struct dir_entry_t *file_entry = NULL;
    int num_entries;
    int found = 0;
    
    /* Looks for the file entry since path only has the file */
    if (path_count == 1) {
        /* If the file already exists at the given path, then show error message */
        if (is_file_in_directory(path[path_i], parent_dir, parent_dir_block_count, superblock)) {
            printf("File %s already exists in the given directory in the file system.\n",  path[path_i]);
        } 
        /* Otherwise, attempts to add the directory entry for the file */
        else {
             /* Note that "(filesize + superblock->block_size - 1) / superblock->block_size" calculates the number of blocks needed to store the file rounded up */
            struct dir_entry_t *entry = create_directory_entry_and_allocate_blocks(file_ptr, parent_dir_starting_block, num_parent_entries, path[path_i], FILE_HEX, filesize, (filesize + superblock->block_size - 1) / superblock->block_size, superblock);
            /* Entry is only created and added if there is enough space for the file */
            if (entry != NULL) {
                file_entry = entry;
            } else {
                printf("Not enough space in the file system.\n");
            }
        }
    }
    else {
        /* Goes through each directory entry of the current parent directory (64 bytes each) until all the associated block are covered 
           or until sub_directory is found */
        int entry_i = 0;
        while (entry_i < num_parent_entries && !found) {
            /* Checks if there is an entry that is a directory and and has the name of the sub_directory being searched for */
            if (strncmp(hex_to_filename(parent_dir[entry_i].filename), path[path_i], FILENAME_LEN) == 0  
                    && (strlen(hex_to_filename(parent_dir[entry_i].filename)) == strlen(path[path_i])
                    && (parent_dir[entry_i].status == DIRECTORY_HEX))) {

                /* sub-directory is found */
                found = 1;
                /* Creates and populates an array of directory entries for the sub-directory found */
                struct dir_entry_t sub_dir[(superblock->block_size / DIR_ENTRY_SIZE) * parent_dir[entry_i].block_count];
                num_entries = read_directory(file_ptr, superblock, sub_dir, parent_dir[entry_i].starting_block, parent_dir[entry_i].block_count);

                /* Looks for the file entry since deepest sub_directory has been reached */
                if (path_i == path_count - 2) {
                    path_i ++;
                    /* If the file already exists at the given path, then show error message */
                    if (is_file_in_directory(path[path_i], sub_dir, parent_dir[entry_i].block_count, superblock)) {
                        printf("File %s already exists in the given directory in the file system.\n",  path[path_i]);
                    } 
                    /* Otherwise, attempts to add the directory entry for the file */
                    else {
                        /* Note that "(filesize + superblock->block_size - 1) / superblock->block_size" calculates the number of blocks needed to store the file rounded up */
                        struct dir_entry_t *entry = create_directory_entry_and_allocate_blocks(file_ptr, parent_dir[entry_i].starting_block, num_entries, path[path_i], FILE_HEX, filesize, (filesize + superblock->block_size - 1) / superblock->block_size, superblock);
                        /* Entry is only created and added if there is enough space for the file */
                        if (entry != NULL) {
                            file_entry = entry;
                        } else {
                            printf("Not enough space in the file system.\n");
                        }
                    }
                } 
                /* Otherwise, sets the current sub-directory as the parent-directory and searches in the next sub-directory. */
                else {
                    path_i ++;
                    file_entry = create_path(file_ptr, path, path_i, path_count, filesize, sub_dir, parent_dir[entry_i].starting_block, parent_dir[entry_i].block_count, num_entries, superblock);
                }
            } 
            entry_i ++;
        }
        /* sub-directory not found and attemps to add the directory entry for the sub-directory  */
        if (!found) {
            struct dir_entry_t *entry = create_directory_entry_and_allocate_blocks(file_ptr, parent_dir_starting_block, num_parent_entries, path[path_i], DIRECTORY_HEX, 0, DIRECTORY_BLOCKS, superblock);
            struct dir_entry_t parent_dir[(superblock->block_size / DIR_ENTRY_SIZE) * parent_dir_block_count];
            /* Updates the directory parent array to include the new entry (if added) */
            num_entries = read_directory(file_ptr, superblock, parent_dir, parent_dir_starting_block, parent_dir_block_count);
            /* Entry is only created and added if there is enough space for the directory */
            if (entry != NULL) {
                file_entry = create_path(file_ptr, path, path_i, path_count, filesize, parent_dir, parent_dir_starting_block, parent_dir_block_count, num_entries, superblock);
            } else {
                printf("Not enough space in the file system.\n");
            }
            /* entry for the directory is not used after creation, so it's freed */
            free(entry);
        } 
    }

    return file_entry;
}

/*
* This method writes a file from the host OS into the file system image.
* @param file_ptr: pointer to the file system image.
* @param file_entry: directory entry for file to be written to the file system image.
* @param src_ptr: source file in the host OS.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return Nothing.
*/
void write_to_filesystem(FILE *file_ptr, struct dir_entry_t *file_entry, FILE *src_ptr, struct superblock_t *superblock) {
    uint32_t block_to_read = file_entry->starting_block; /* First block to be read is the starting block */
    int block_count = 0;
    int total_bytes_read = 0;
    int bytes_read = 0;
    uint8_t block_buf[superblock->block_size];

    /* Reads the source file and writes to all the blocks allocated to the file and also checks if it reaches the ending FAT entry (0xffffffff) */
    while (block_count < file_entry->block_count && block_to_read < END_VAL) {

        /* If the bytes left to be read are less than a block size then only that many bytes are read from the source file */
        if ((file_entry->size - total_bytes_read) < superblock->block_size) {
            if ((bytes_read = fread(block_buf, sizeof(uint8_t), file_entry->size - total_bytes_read, src_ptr)) < file_entry->size - total_bytes_read) {
                printf("Failed to read file block.\n");
                exit(EXIT_FAILURE);
            }
            total_bytes_read += bytes_read;
        }
        /* Otherwise, reads the entire block from the source file */
        else {
            if ((bytes_read = fread(block_buf, sizeof(uint8_t), superblock->block_size, src_ptr)) < superblock->block_size) {
                printf("Failed to read file block.\n");
                exit(EXIT_FAILURE);
            }
            total_bytes_read += bytes_read;
        }

        /* Moves the file pointer to the start of the current block */
        fseek(file_ptr, block_to_read * superblock->block_size, SEEK_SET);

        /* Writes the read block into the file system */
        if (fwrite(block_buf, sizeof(uint8_t), superblock->block_size, file_ptr) == 0) {
            printf("Failed to write file block.\n");
            exit(EXIT_FAILURE);
        } 
    
        /* Moves the file entry to the FAT entry for the current block */
        fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + (block_to_read * FAT_ENTRY_SIZE), SEEK_SET);

        /* Reads the FAT entry and makes sure its value is interpreted as big-endian  */
        /* This entry value is the next block that is allocated to the file unless it's 0xffffffff   */
        if (fread(&block_to_read, FAT_ENTRY_SIZE, 1, file_ptr) == 0) {
            printf("This one.\n");
            printf("Failed to read fat entry.\n");
            exit(EXIT_FAILURE);
        }
        block_to_read = be32toh(block_to_read);

        /* Keeps track of the blocks written so far */
        block_count ++;
    }

    /* Closes the destination file */
    if (fclose(src_ptr) == EOF) {
        perror("fclose");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[]) { 
    char *file_system;
    FILE *file_ptr; 
    FILE *src_ptr;
    char *path_input; 
    char **path;
    int path_count = 0;
    char *src_filename;
    int num_root_entries;
    struct dir_entry_t *file_entry = NULL;
    struct superblock_t *superblock;

    /* Dynamically allocates the structs */
    if ((superblock = (struct superblock_t *) malloc(sizeof(struct superblock_t))) == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    
    /* Checks if the file system image, source filename, and the intended path to the file in the file system are provided and nothing more or less */
    if (argc != 4) {
        printf("Too many or too few arguments, use: ./diskinfo test.img source_file /path_to_file\n");
        exit(EXIT_FAILURE);
    }

    file_system = argv[1];
    src_filename = argv[2];
    path_input = argv[3];

    /* Tokenizes the sub-directories if it's a valid path (not ending in /) */
    if (path_input[strlen(path_input) - 1] != '/') {
         path_count = read_path(path_input, &path);
    }
    
    /* Opens the file system image */
    if ((file_ptr = fopen(file_system, "rb+")) == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    /* Opens the file with the provided source filename if it exists */
    if ((src_ptr = fopen(src_filename, "rb")) == NULL) {
        printf("File not found.\n");
        exit(EXIT_FAILURE);
    }

    /* Extracts file system information */
    read_superblock(file_ptr, superblock);
    
    /* Creates and populates an array of directory entries for the root directory */
    struct dir_entry_t root_dir[(superblock->block_size / DIR_ENTRY_SIZE) * superblock->root_dir_block_count];
    num_root_entries = read_directory(file_ptr, superblock, root_dir, superblock->root_dir_start_block, superblock->root_dir_block_count);

    /* Only creates the path for the file if the given path is valid */
    if (path_count > 0) {
        file_entry = create_path(file_ptr, path, 0, path_count, get_file_size(src_ptr), root_dir, superblock->root_dir_start_block, superblock->root_dir_block_count, num_root_entries, superblock);
    }
    /* Otherwise, show error message */
    else {
        printf("Invalid file path.\n");
    }
    /* Starts writing the file to the file system if there are no error (enough space and doesn't already exist)  */
    if (file_entry != NULL) {
        write_to_filesystem(file_ptr, file_entry, src_ptr, superblock);
    }
    /* Otherwise, an error message is already shown, just exit with error */
    else {
        exit(EXIT_FAILURE);
    }
    
    /* Frees dynamically allocated structs and arrays */
    free(superblock);
    free(file_entry);
    free_string_array(path, path_count);

    /* Closes the file system image */
    if (fclose(file_ptr) == EOF) {
        perror("fclose");
        exit(EXIT_FAILURE);
    }
}