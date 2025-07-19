/* 
 * diskget program
 * CSC 360, Summer 2025
 *
 * A program that copies a file from the file system image to the current directory in the host operating system. 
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
* This method searches if the file exists in the given directory and returns its entry.
* @param filename: filename of the file being searched for.
* @param dir: array of directory entries for the directory being searched.
* @param dir_block_count: number of blocks used to store the directory being searched.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return struct dir_entry_t *: directory entry for the desired file if it exists, otherwise NULL.
*/
struct dir_entry_t *find_file_in_directory(char *filename, struct dir_entry_t *dir, u_int32_t dir_block_count, struct superblock_t *superblock) {
    /* By default NULL if the file doesn't exist in the directory */
    struct dir_entry_t *file_entry = NULL;

    /* Goes through each directory entry of the directory (64 bytes each) until all the associated block are covered */
    for (int i = 0; (i * DIR_ENTRY_SIZE) < superblock->block_size * dir_block_count; i += 1) {

        /* Checks if there is an entry that is a file and and has the name of the file being searched for */
        if (strncmp(hex_to_filename(dir[i].filename), filename, FILENAME_LEN) == 0  
                && (strlen(hex_to_filename(dir[i].filename)) == strlen(filename)
                && (dir[i].status == FILE_HEX))) {
            
            /* Dynamically allocates the matching entry for returning */
            if ((file_entry = (struct dir_entry_t *) malloc(sizeof(struct dir_entry_t))) == NULL) {
                perror("malloc");
                exit(EXIT_FAILURE);
            }
            *file_entry = dir[i];
        }
    }

    return file_entry;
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

    int entry_i = 0;
    int found_empty_entry = 0;
    /* Goes through each directory entry of the directory (64 bytes each) until all the associated block are covered or there are no more non-empty entries */
    while ((entry_i * DIR_ENTRY_SIZE) < superblock->block_size * block_count && !found_empty_entry) {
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
             dir[entry_i] = *buf;
             entry_i ++;
        } else {
            found_empty_entry = 1;
        }

        /* Frees the buffers for the next directory entry */
        free(buf);
        free(create_time_buf);
        free(modify_time_buf);
    }
    return entry_i;
}


/*
* This method recursively searches if the file exists at any level in the root-directory and returns its entry.
* @param file_ptr: pointer to the file system image.
* @param path: array of sub-directories/files with the last element being the desired file to find.
* @param path_i: index of the directory/file from path in the current recusion step (initially 0).
* @param path_count: number of sub-directories/files in path.
* @param parent_dir: array of directory entries for the parent directory being searched in the current recusion step (initially root directory).
* @param parent_dir_block_count: number of blocks used to store the parent directory being searched in the current recusion step.
* @param num_parent_entries: the number of directory entries in the parent directory.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return struct dir_entry_t *: directory entry for the desired file if it exists, otherwise NULL.
*/
struct dir_entry_t *find_file(FILE *file_ptr, char **path, int path_i, int path_count, struct dir_entry_t *parent_dir, u_int32_t parent_dir_block_count, int num_parent_entries, struct superblock_t *superblock) {
    /* File entry is NULL by default in case any sub-directory in the path is not found */
    struct dir_entry_t *file_entry = NULL;
    int num_entries;
    int found = 0;
    
    /* Looks for the file entry and store it if it exists (otherwise NULL) since path only has file */
    if (path_count == 1) {
        file_entry = find_file_in_directory(path[path_i], parent_dir, parent_dir_block_count, superblock);
    }
    else {
        int entry_i = 0;
        /* Goes through each directory entry of the current parent directory (64 bytes each) until all the associated block are covered 
           or until sub_directory is found */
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

                /* Looks for the file entry and store it if it exists (otherwise NULL) since deepest sub_directory has been reached */
                if (path_i == path_count - 2) {
                    path_i ++;
                    file_entry = find_file_in_directory(path[path_i], sub_dir, parent_dir[entry_i].block_count, superblock);
                } 
                /* Otherwise, sets the current sub-directory as the parent-directory and searches in the next sub-directory. */
                else {
                    path_i ++;
                    file_entry = find_file(file_ptr, path, path_i, path_count, sub_dir, parent_dir[entry_i].block_count, num_entries, superblock);
                }
            }
            entry_i ++;
        } 
    }

    

    return file_entry;
}

/*
* This method writes a file from the file system image into the host OS.
* @param file_ptr: pointer to the file system image.
* @param file_entry: directory entry for file to be written from the file system image.
* @param dst_filename: filename of the destination file in the host OS.
* @param superblock: pointer to the struct where all the superblock information is stored.
* @return Nothing.
*/
void write_file(FILE *file_ptr, struct dir_entry_t *file_entry, char *dst_filename, struct superblock_t *superblock) {
    FILE *dst_ptr; 
    uint32_t block_to_read = file_entry->starting_block; /* First block to be read is the starting block */
    int block_count = 0;
    int total_bytes_written = 0;
    int bytes_written = 0;
    uint8_t block_buf[superblock->block_size];

    /* Creates a file with the provided destination filename or replaces it if it already exists */
    if ((dst_ptr = fopen(dst_filename, "wb")) == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    /* Reads and writes all the blocks allocated to the file and also checks if it reaches the ending FAT entry (0xffffffff) */
    while (block_count < file_entry->block_count && block_to_read < END_VAL) {
        /* Moves the file pointer to the start of the current block */
        fseek(file_ptr, block_to_read * superblock->block_size, SEEK_SET);
        
        /* Reads the block and stores it in the buffer */
        if (fread(block_buf, sizeof(uint8_t), superblock->block_size, file_ptr) < superblock->block_size) {
            printf("Failed to read file block.\n");
            exit(EXIT_FAILURE);
        } 

        /* If the bytes left to be written are less than a block size then only that many bytes are written */
        if ((file_entry->size - total_bytes_written) < superblock->block_size) {
            if ((bytes_written = fwrite(block_buf, sizeof(uint8_t), file_entry->size - total_bytes_written, dst_ptr)) == 0) {
                printf("Failed to write file block.\n");
                exit(EXIT_FAILURE);
            }
            total_bytes_written += bytes_written;
        }
        /* Otherwise, writes the entire block */
        else {
            if ((bytes_written = fwrite(block_buf, sizeof(uint8_t), superblock->block_size, dst_ptr)) == 0) {
                printf("Failed to write file block.\n");
                exit(EXIT_FAILURE);
            }
            total_bytes_written += bytes_written;
        }
    
        /* Moves the file entry to the FAT entry for the current block */
        fseek(file_ptr, (superblock->fat_start_block * superblock->block_size) + (block_to_read * FAT_ENTRY_SIZE), SEEK_SET);

        /* Reads the FAT entry and makes sure its value is interpreted as big-endian  */
        /* This entry value is the next block that is allocated to the file unless it's 0xffffffff   */
        if (fread(&block_to_read, FAT_ENTRY_SIZE, 1, file_ptr) == 0) {
            printf("Failed to read fat entry.\n");
            exit(EXIT_FAILURE);
        }
        block_to_read = be32toh(block_to_read);

        /* Keeps track of the blocks read so far */
        block_count ++;
    }

    /* Closes the destination file */
    if (fclose(dst_ptr) == EOF) {
        perror("fclose");
        exit(EXIT_FAILURE);
    }
}

int main(int argc, char *argv[]) { 
    char *file_system;
    FILE *file_ptr; 
    char **path;
    int path_count;
    char *dest_filename;
    int num_root_entries;
    struct superblock_t *superblock;
    struct dir_entry_t *file_entry = NULL;

    /* Dynamically allocates the structs */
    if ((superblock = (struct superblock_t *) malloc(sizeof(struct superblock_t))) == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    
    /* Checks if the file system image, path to the file in the file system, and destination filename are provided and nothing more or less */
    if (argc != 4) {
        printf("Too many or too few arguments, use: ./diskinfo test.img /path_to_file destination_file\n");
        exit(EXIT_FAILURE);
    }

    file_system = argv[1];

    /* Tokenizes the sub-directories */
    path_count = read_path(argv[2], &path);

    dest_filename = argv[3];
    
    /* Opens the file system image */
    if ((file_ptr = fopen(file_system, "rb")) == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }
    
    /* Extracts file system information */
    read_superblock(file_ptr, superblock);
    
    /* Creates and populates an array of directory entries for the root directory */
    struct dir_entry_t root_dir[(superblock->block_size / DIR_ENTRY_SIZE) * superblock->root_dir_block_count];
    num_root_entries = read_directory(file_ptr, superblock, root_dir, superblock->root_dir_start_block, superblock->root_dir_block_count);


    /* Only looks for the file if the given path is not just the root directory ("/") */
    if (path_count > 0) {
        file_entry = find_file(file_ptr, path, 0, path_count, root_dir, superblock->root_dir_block_count, num_root_entries, superblock);
    } 
    /* Starts writing the file to the current directory in the host if it exists  */
    if (file_entry != NULL) {
        write_file(file_ptr, file_entry, dest_filename, superblock);
    }
    /* Otherwise, shows an error message */
    else {
        printf("File not found.\n");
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