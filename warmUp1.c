/**********************
 * By Cameron Fox
 * 8/20/25
 **********************/
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// 8 general purpose 32-bit registers
uint32_t registers[8];
// Reminder this will set everything to zero sense it is a global variable.

// Array 0 (program memory)
uint32_t *memory0 = NULL;
size_t program_size = 0;
size_t length;
// Program Counter
size_t pc = 0;
int loop = 1;
#define MAX_ARRAYS 10000000
typedef struct {
    uint32_t **arrays;
    size_t *array_sizes;
    int *array_in_use;
    size_t capacity;
} ArrayManager;

ArrayManager array_manager = {NULL, NULL, NULL, 0};

void initialize_array_manager(size_t capacity) {
    array_manager.capacity = capacity;
    array_manager.arrays = calloc(capacity, sizeof(uint32_t *));
    array_manager.array_sizes = calloc(capacity, sizeof(size_t));
    array_manager.array_in_use = calloc(capacity, sizeof(int));
    if (!array_manager.arrays || !array_manager.array_sizes || !array_manager.array_in_use) {
        perror("Failed to initialize array manager");
        exit(1);
    }
}

void free_array_manager() {
    for (size_t i = 0; i < array_manager.capacity; i++) {
        free(array_manager.arrays[i]);
    }
    free(array_manager.arrays);
    free(array_manager.array_sizes);
    free(array_manager.array_in_use);
}

// Printing Method for Registers
void print_bits(uint32_t value)
{
    for (int i = 31; i >= 0; i--)
    {
        printf("%d", (value >> i) & 1);
        if (i % 8 == 0 && i != 0)
        {
            printf(" "); // space every byte
        }
    }
}

// Loading in the programs and putting them into the registers
size_t load_program(const char *filename) {
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        perror("Error opening file");
        exit(1);
    }

    fseek(fp, 0, SEEK_END);
    long file_size = ftell(fp);
    rewind(fp);

    size_t word_count = file_size / 4;
    memory0 = realloc(memory0, word_count * sizeof(uint32_t));
    if (!memory0) {
        perror("Memory allocation failed");
        fclose(fp);
        exit(1);
    }

    for (size_t i = 0; i < word_count; i++) {
        uint8_t bytes[4];
        fread(bytes, 1, 4, fp);
        memory0[i] = (bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
    }

    fclose(fp);
    program_size = word_count;
    return word_count;
}

// Decode opcode and update registers
uint32_t execute(size_t instr)
{
    uint32_t opcode = (instr >> 28) & 0xF;
    uint32_t regA = (instr >> 6) & 0x7;
    uint32_t regB = (instr >> 3) & 0x7;
    uint32_t regC = instr & 0x7;
    uint32_t value;
    uint32_t arrayIndex;
    uint32_t offset;

    //printf("Operation Code: %u\n", opcode);
   // printf("\nOpcode: %u, regA: %u, regB: %u, regC: %u\n", opcode, regA, regB, regC);
    //printf("Register[regA]: %u, Register[regB]: %u, Register[regC]: %u\n", registers[regA], registers[regB], registers[regC]);
    switch (opcode)
    {
    case 0: // Conditional Move
        if (registers[regC] != 0)
        {
            registers[regA] = registers[regB];
        }
        pc++;
        break;

    case 1: // Array Index
        arrayIndex = registers[regB];
        offset = registers[regC];
        if (arrayIndex == 0)
        {
            // special case: load from program memory
            if (offset >= program_size)
            {
                fprintf(stderr, "Array Index out of bounds in memory0: %u\n", offset);
                exit(1);
            }
            registers[regA] = memory0[offset];
        }
        else
        {
            if (!array_manager.array_in_use[arrayIndex])
            {
                fprintf(stderr, "Array Index into unused segment %u\n", arrayIndex);
                exit(1);
            }
            if (offset >= array_manager.array_sizes[arrayIndex])
            {
                fprintf(stderr, "Array Index out of bounds: segment %u offset %u\n",
                        arrayIndex, offset);
                exit(1);
            }
            registers[regA] = array_manager.arrays[arrayIndex][offset];
        }

        pc++;
        break;

    case 2: // Array Update
        arrayIndex = registers[regA];
        offset = registers[regB];
        value = registers[regC];
        if (arrayIndex == 0)
        {
            if (offset < program_size)
            {
                memory0[offset] = value; // Update program memory
            }
            else
            {
                fprintf(stderr, "Array Update out of bounds in memory0: %u\n", offset);
                exit(1);
            }
        }
        else
        {
            if (!array_manager.array_in_use[arrayIndex])
            {
                fprintf(stderr, "Array Update into unused segment %u\n", arrayIndex);
                exit(1);
            }
            if (offset < array_manager.array_sizes[arrayIndex])
            {
                array_manager.arrays[arrayIndex][offset] = value; // Update other arrays
            }
            else
            {
                fprintf(stderr, "Array Update out of bounds: segment %u offset %u\n",
                        arrayIndex, offset);
                exit(1);
            }
        }
        // printf("opCode 2: arrayIndex: %u, offset: %u, value: %u\n", arrayIndex, offset, value);
        pc++;
        break;

    case 3: // Addition
        // printf("Register[regA]: %u\n", registers[regA]);
        registers[regA] = (registers[regB] + registers[regC]) & 0xFFFFFFFFu;
        // printf("Register[regA] is now %u\n", registers[regA]);
        pc++;
        break;

    case 4: // Multiplication
        registers[regA] = (registers[regB] * registers[regC]) & 0xFFFFFFFF;
        pc++;
        break;

    case 5: // Division
        if (registers[regC] == 0)
        {
            fprintf(stderr, "Divide by zero!\n");
            exit(1);
        }
        registers[regA] = registers[regB] / registers[regC];
        pc++;
        break;

    case 6: // Nand
        registers[regA] = ~(registers[regB] & registers[regC]);
        pc++;
        break;

    case 7: // Halt
        // printf("Halt encountered\n");
        exit(0);
        //break;
    case 8: // Allocation
        length = registers[regC];
        int id = -1;
        if(loop >= array_manager.capacity - 100) {
            loop = 1;
        }
        // Find the first unused array slot 
        for (; loop < array_manager.capacity; loop++) {
            if (!array_manager.array_in_use[loop]) {
                id = loop;
                break;  
            }
        }

        if (id == -1) {
            fprintf(stderr, "No free array slots available.\n");
            exit(1);
        }
        array_manager.arrays[id] = calloc(length, sizeof(uint32_t));
        if (!array_manager.arrays[id]) {
            perror("Allocation failed");
            exit(1);
        }

        array_manager.array_sizes[id] = length;
        array_manager.array_in_use[id] = 1;
        registers[regB] = id;
        pc++;
        break;
    case 9: // Disallocation
        id = registers[regC];
        if (id == 0)
        {
            fprintf(stderr, "Error: attempt to abandon array 0 (forbidden)\n");
            exit(1);
        }
        if (!array_manager.array_in_use[id])
        {
            fprintf(stderr, "Error: attempt to abandon nonexistent array %u\n", id);
            exit(1);
        }
        if(loop > id){
            loop = id;
        }
        
        free(array_manager.arrays[id]);     // release memory
        array_manager.arrays[id] = NULL;    // avoid dangling pointer
        array_manager.array_in_use[id] = 0; // mark slot free
        array_manager.array_sizes[id] = 0;  // optional, cleanup

        // printf("Opcode 9 (abandon): id=%u freed\n", id);

        pc++;
        break;

    case 10: // OutPut
        // printf("OpCode 10\n");
        value = registers[regC]; // get the value in register C
        if (value > 255)
        {
            fprintf(stderr, "Error: output value %u is > 255\n", value);
            exit(1);
        }
        putchar((char)value); // print it as an ASCII character
        pc++;
        // printf("C = %u\n", regC);
        // printf("Value in Register C: %u\n", registers[regC]);
        break;
    case 11: // Input
        int c = getchar();
        if (c == EOF)
        {
            registers[regC] = ~0; // all 1s
        }
        else
        {
            registers[regC] = (uint32_t)c;
        }
        
    //    printf("Register[regA]: %u, Register[regB]: %u, Register[regC]: %u\n", registers[regA], registers[regB], registers[regC]);

        pc++;
        break;

    case 12: // Load Program
        uint32_t arrayIndex = registers[regB];
        uint32_t newPC = registers[regC];

        if (arrayIndex != 0) {
            // size_t size = array_manager.array_sizes[arrayIndex];
            uint32_t *newMemory = malloc(array_manager.array_sizes[arrayIndex] * sizeof(uint32_t));
            if (!newMemory) { perror("malloc failed"); exit(1); }
            memcpy(newMemory, array_manager.arrays[arrayIndex], array_manager.array_sizes[arrayIndex] * sizeof(uint32_t));
            free(memory0);
            memory0 = newMemory;
            program_size = array_manager.array_sizes[arrayIndex];
        }
        pc = newPC;
        break;

    case 13: // Load Immediate
        regA = (instr >> 25) & 0x7;
        value = instr & 0x1FFFFFF;
        registers[regA] = value;
        // printf("Opcode 13: regA=%u Register[regA]=%u instr%lu\n", regA, registers[regA], instr);
        pc++;
        break;

    default:
        fprintf(stderr, "Error: Opcode %u not implemented or does not exist.\n", opcode);
        exit(1);
    }
    // printf("Register[regA]: %u, Register[regB]: %u, Register[regC]: %u\n", registers[regA], registers[regB], registers[regC]);
}

// Main. Takes in the program and passes it off.
int main(int argc, char *argv[])
{
    size_t words = 0;
    size_t i = 0;
    pc = 0;

    if (argc < 2)
    {
        printf("Usage: %s <program.um>\n", argv[0]);
        return 1;
    }
    initialize_array_manager(MAX_ARRAYS);

    // printf("Loading program: %s\n", argv[1]);
    words = load_program(argv[1]);
    array_manager.arrays[0] = memory0;
    array_manager.array_sizes[0] = program_size;
    array_manager.array_in_use[0] = 1;

    // printf("Program loaded with %zu words\n", words);

    // Print first 5 words as bits
    /**for (i = 0; i < (words < 5 ? words : 5); i++) {
        printf("Word %zu: ", i);
        print_bits(memory0[i]);
        printf("\n");
    } **/

    while (pc < program_size)
    {
        execute(memory0[pc]);

        // Print the Registery

        /** printf("Registers Printing \n");
         for(i = 0; i < 8; i++){
           printf("R%ld = ", i);
           print_bits(registers[i]);
           printf("\n");
         } */
    }
    free_array_manager();
    free(memory0);
    return 0;
}
