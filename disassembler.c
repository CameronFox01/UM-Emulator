/**********************
* Disassembler
* By Cameron Fox
* 8/22/25
**********************/
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

//Global Variables 
uint32_t *memory0 = NULL;
size_t program_size = 0;
size_t pc;

//Reads the program in
size_t loadProgram(const char *filename)
{
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Error opening file");
        exit(1);
    }

    // Temporary buffer for file contents
    uint8_t bytes[4];

    // Find file size to allocate exact memory
    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    rewind(fp);

    size_t word_count = file_size / 4;
    memory0 = malloc(word_count * sizeof(uint32_t));
    if (!memory0) {
        perror("Memory allocation failed");
        fclose(fp);
        exit(1);
    }

    size_t i = 0;
    while (fread(bytes, 1, 4, fp) == 4) {
        uint32_t word = (bytes[0] << 24) |
                        (bytes[1] << 16) |
                        (bytes[2] << 8)  |
                        (bytes[3]);
        memory0[i++] = word;
    }

    fclose(fp);
    program_size = word_count;
    return word_count;
}

//OpCode Printer
void opCodePrinter(size_t instr){
    uint32_t opcode = (instr >> 28) & 0xF;
    
    printf("OpCode is %u \n", opcode);
}

int main(int argc, char *argv[])
{
    size_t wordCount = 0;
    int i = 0;
    uint32_t instr;
    pc = 0;
    // Check to make sure that files are being entered. 
    if(argc >= 2){
        wordCount = loadProgram(argv[1]);
    } else {
        printf("No File entered. Ending Project...\n");
        return 1;
    }
    printf("File Opened with %ld words\n", wordCount);

    printf("Printing the OpCodes\n");
    while(pc < wordCount){
        instr = memory0[pc];
        opCodePrinter(instr);
        pc++;
    }

    free(memory0);
    return 0;
}