#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define BINARY_DIGITS 15
#define MAX_BINARY_VALUE 32767

typedef struct {
    char* key;
    int value;
} Symbol;

typedef struct {
    Symbol* data;
    size_t size;
    size_t capacity;
} SymbolTable;

// Prototypes
static void rw_asm(SymbolTable*);
static void first_pass(SymbolTable*);
static char* break_after(char*);
static char* remove_comments(char*);
static char* identify_string(char*, SymbolTable*, int*);
static char* c_dest(char*);
static char* c_jump(char*);
static char c_instruct(char*);
static char* a_instruct(char*);
static char* jump_bits(char, char*);
static char set_a(char*);
static char* intToBinary(int);
static char digitToChar(int);
static int stringToInt(const char*);
static int charToDigit(char);
static char* build_instruct(char*, char, char*, char*);
static char* dest_bits(char*);
static char* break_before(char*, char);
static char* comp_bits(char*);
static char* break_comp(char*, char);
static void sTableInit(SymbolTable*);
static void sTableFree(SymbolTable*);
static void sTablePrint(const SymbolTable*);
static void sTableGrow(SymbolTable*);
static int sTablePut(SymbolTable*, char*, int);
static int sTableGet(const SymbolTable*, const char*);
static char* find_labels(char*);

int main() {
    // Create an empty symbol table
    SymbolTable theTable;
    sTableInit(&theTable);

    // Add predefined symbols for Nand2Tetris
    sTablePut(&theTable, "R0", 0);
    sTablePut(&theTable, "R1", 1);
    sTablePut(&theTable, "R2", 2);
    sTablePut(&theTable, "R3", 3);
    sTablePut(&theTable, "R4", 4);
    sTablePut(&theTable, "R5", 5);
    sTablePut(&theTable, "R6", 6);
    sTablePut(&theTable, "R7", 7);
    sTablePut(&theTable, "R8", 8);
    sTablePut(&theTable, "R9", 9);
    sTablePut(&theTable, "R10", 10);
    sTablePut(&theTable, "R11", 11);
    sTablePut(&theTable, "R12", 12);
    sTablePut(&theTable, "R13", 13);
    sTablePut(&theTable, "R14", 14);
    sTablePut(&theTable, "R15", 15);
    sTablePut(&theTable, "SCREEN", 16384);
    sTablePut(&theTable, "KBD", 24576);
    sTablePut(&theTable, "SP", 0);
    sTablePut(&theTable, "LCL", 1);
    sTablePut(&theTable, "ARG", 2);
    sTablePut(&theTable, "THIS", 3);
    sTablePut(&theTable, "THAT", 4);
    sTablePrint(&theTable);
    puts("Symbol Table created.\n");

    // Pass 1
    first_pass(&theTable);
    puts("PASS 1: COMPLETE.\n");

    // Pass 2
    rw_asm(&theTable);
    sTablePrint(&theTable);
    puts("PASS 2: COMPLETE.\n");
    sTableFree(&theTable);

    return 0;
}

// Returns a copy of the chars in a string after a character break
static char* break_after(char* string) {
    int str_size = strlen(string) + 1;
    int break_pos = 0;

    // Identify tabs and white spaces
    for (int i = 0; i <= str_size; i++) {
        if (string[i] == '\t') {
            break_pos += 1;
        } else if (string[i] == ' ') {
            break_pos += 1;
        } else {
            break;
        }
    }

    // Allocate the memory based on the new calculated size
    int new_size = str_size - break_pos;
    char* after_copy = malloc(sizeof(char) * new_size);
    if (!after_copy) {
        after_copy = NULL;
        puts("Error: couldn't allocate memory!");
    }

    // Uses a different variable to index the copy
    int counter = 0;
    for (int i = break_pos; i < str_size; i++) {
        after_copy[counter] = string[i];
        counter += 1;
    }
    after_copy[new_size] = '\0';
    return after_copy;
}

// Returns a copy of the chars in a string without trailing comments
static char* remove_comments(char* string) {
    int str_size = strlen(string);
    int loops = 0;
    for (int i = 0; i <= str_size; i++) {
        if (string[i] == '/' || string[i] == ' ') { // check for spaces too
            break;
        } else {
            loops += 1;
        }
    }

    // If it breaks immediately, it's a comment. Return it immediately.
    if (loops == 0) {
        return string;
    }

    int copy_size = loops;
    char* copy = malloc(sizeof(char) * copy_size + 1);
    if (!copy) {
        copy = NULL;
        puts("Error: couldn't allocate memory!");
    } else {
        for (int i = 0; i < copy_size; i++) {
            copy[i] = string[i];
        }
        copy[copy_size] = '\0';
    }
    return copy;
}

// Identifies if a string is empty, a comment, or some type of instruction
static char* identify_string(char* string, SymbolTable* table, int* var) {
    char* type = NULL;
    char slashes[] = "//";
    char compare[] = "  ";
    for (int i = 0; i < 2; i++) {
        compare[i] = string[i];
    }

    // Check if it's a C instruction first
    // If yes, then check if it's a destination or a jump
    char dest_or_jmp = c_instruct(string);
    if (dest_or_jmp == 'D') {
        char break_on = '=';
        char* grab_dest = break_before(string, break_on);
        char* dest = dest_bits(grab_dest); // return 3 bits
        char* grab_comp = break_comp(string, break_on);
        char a_bit = set_a(grab_comp); // return '0' or '1'
        char* comp = comp_bits(grab_comp); // return 6 bits
        char* jump = jump_bits(dest_or_jmp, string); // return "000"
        type = build_instruct(dest, a_bit, comp, jump);

        // Free all the memory before returning the final identified string
        free(jump);
        free(grab_dest);
        free(dest);
        free(grab_comp);
        free(comp);
        return type;
    } else if (dest_or_jmp == 'J') {
        char break_on = ';';
        char* dest = dest_bits(string); // passing a jump to dest_bits returns "000"
        char* grab_comp = break_before(string, break_on);
        char a_bit = set_a(grab_comp); // return '0' or '1'
        char* comp = comp_bits(grab_comp); // return 6 bits
        char* grab_jump = break_comp(string, break_on); // modified break_after
        char* jump = jump_bits(dest_or_jmp, grab_jump); // return j1-j3 bits
        type = build_instruct(dest, a_bit, comp, jump);

        // Free the memory
        free(jump);
        free(grab_comp);
        free(dest);
        free(comp);
        free(grab_jump);
        return type;
    }

    // Check other conditions
    if (strlen(string) == 0) {
        char empty_msg[] = "Empty";
        int empty_sz = strlen(empty_msg);
        type = malloc(sizeof(char) * empty_sz + 1);
        snprintf(type, sizeof(type), "%s", empty_msg);
        return type;
    } else if (strcmp(slashes, compare) == 0) {
        char comm_msg[] = "Comment";
        int comm_sz = strlen(comm_msg);
        type = malloc(sizeof(char) * comm_sz + 1);
        snprintf(type, sizeof(type), "%s", comm_msg);
        return type;
    } else if (string[0] == '@') {
        type = a_instruct(string);
        // If the A instruction starts with a letter, it's a variable.
        if (isalpha(type[0])) {
            // check symbol table to see if it's present
            int value = sTableGet(table, type);

            // if not, add it
            if (value == -1) {
                sTablePut(table, type, *var);
                *var += 1;
                int value = sTableGet(table, type);
                return intToBinary(value);
            } else {
                // if it is, get value of var and translate it like normal
                return intToBinary(value);
            }
        } else {
            int digit = stringToInt(type);
            return intToBinary(digit);
        }
    } else {
        char err_msg[] = "Error";
        int err_sz = strlen(err_msg);
        type = malloc(sizeof(char) * err_sz + 1);
        snprintf(type, sizeof(type), "%s", err_msg);
        return type;
    }
}

// Converts a number from 0 to 32767 into binary
static char* intToBinary(int num){
    if(num < 0 || num > MAX_BINARY_VALUE){
        return NULL;
    }

    char *result = malloc(BINARY_DIGITS + 1); //+1 for the '\0' at the end
    if(result == NULL){
        return NULL;
    }

    //set each element of result, from 0 to BINARY_DIGITS - 1, to '0'
    for (int i = 0; i < BINARY_DIGITS-1; i++) {
        result[i] = '0';
    }

    for (int pos = BINARY_DIGITS-1; pos >= 0; pos--) {
        if (num % 2 == 1) {
            num = num / 2;
            result[pos] = digitToChar(1);
        } else {
            num = num / 2;
            result[pos] = digitToChar(0);
        }
    }
    result[BINARY_DIGITS] = '\0';
    return result;
}

// Converts a 0-9 integer to a character, or returns '\0' if it's out of range
static char digitToChar(int num){
    if(num < 0 || num > 9){
        return '\0';
    }
    return (char)(num + '0');
}

// Converts a string of digits to an integer
static int stringToInt(const char* string){
    int len = strlen(string);
    int sum = 0;
    int place = 1;

    for (int i = len-1; i >= 0; i--) {
        //printf("%c\n", string[i]);
        int digit = charToDigit(string[i]);
        if (digit == -1) {
            return -1;
        }
        else {
            sum = sum + digit * place;
            place = place * 10;
        }
    }
    return sum;
}

//converts a '0'-'9' character to an integer, or returns -1 if it isn't a digit
static int charToDigit(char digit){
    if(digit < '0' || digit > '9'){
        return -1;
    }
    return digit - '0'; // digit - 48 (the ASCII value of 0)
}

// Identify a C instruction and see if it's a destination or a jump instruction
static char c_instruct(char* string) {
    if (string[0] == 'M' || string[0] == 'D' || string[0] == 'A' ||
        string[0] == '0' || string[0] == '1' || string[0] == '-' ||
        string[0] == '!') {
        for (int i = 0; i <= strlen(string); i++) {
            if (string[i] == '=') {
                return 'D'; // Destination
            } else if (string[i] == ';') {
                return 'J'; // Jump
            } else {
                continue;
            }
        }
    }
    return 'N'; // Neither condition is met
}

// Takes a C instruction and returns a string that confirms it's a destination
static char* c_dest(char* instruct) {
    char dest_msg[] = "Destination";
    int dest_sz = strlen(dest_msg);
    char* dest = malloc(sizeof(char) * dest_sz + 1);
    strncpy(dest, dest_msg, dest_sz);
    dest[dest_sz] = '\0';
    return dest;
}

// Takes a C instruction and returns a string that confirms it's a jump
static char* c_jump(char* instruct) {
    char jmp_msg[] = "Jump";
    int jmp_sz = strlen(jmp_msg);
    char* jump = malloc(sizeof(char) * jmp_sz + 1);
    strncpy(jump, jmp_msg, jmp_sz);
    jump[jmp_sz] = '\0';
    return jump;
}

// Reads an asm file and outputs the result to a new file
// Pass 2: deal with variables and translate all A and C instructions
static void rw_asm(SymbolTable* table) {
    FILE* inputFile = NULL;
    FILE* outputFile = NULL;
    const int bufferSize = 256;
    int var_start = 16;

    inputFile = fopen("pass_1.txt", "r");
    outputFile = fopen("pass_2.txt", "w");

    if (inputFile == NULL) {
        puts("Error opening input file");
    } else if(outputFile == NULL) {
        puts("Error opening output file");
    } else {
        char buffer[bufferSize];

        // While there's data in the file, read the line into a temporary buffer
        while(fgets(buffer, bufferSize, inputFile) != NULL){
            buffer[strcspn(buffer, "\r\n")] = 0;
            printf("Start: %s\n", buffer);

            char* identify = NULL;
            identify = identify_string(buffer, table, &var_start);
            printf("Identify: %s\n", identify);

            // Logic for identify_string()
            if (strcmp(identify, "Error") == 0) {
                puts("ERROR");
                continue;
            } else if (strcmp(identify, "Empty") == 0) {
                puts("Empty. Continue");
                continue;
            } else if (strcmp(identify, "Comment") == 0) {
                puts("Comment. Continue");
                continue;
            } else {
                puts("Line wrote. Restart.");
                fputs(identify, outputFile);
                fputs("\n", outputFile);
            }

            // Memory deallocation
            free(identify);
        }
        puts("PASS 2: EXITS LOOP");
        fclose(inputFile);
        fclose(outputFile);
    }
}

// Reads an asm file and prepares it for Pass 2
// Pass 1: check for labels and insert into symbol table
static void first_pass(SymbolTable* table) {
    // Pointers and buffer for data
    FILE* inputFile = NULL;
    FILE* outputFile = NULL;
    const int bufferSize = 256;
    char inputFileName[bufferSize];

    printf("Please enter an input filename: ");
    fgets(inputFileName, bufferSize, stdin);
    inputFileName[strcspn(inputFileName, "\n")] = 0; // removes the \n
    inputFile = fopen(inputFileName, "r");
    outputFile = fopen("pass_1.txt", "w");

    // File error checking
    if (inputFile == NULL) {
        puts("Error opening input file");
    } else if(outputFile == NULL) {
        puts("Error opening output file");
    } else {
        char buffer[bufferSize];

        // Order for processing each line in buffer is below
        int line_num = 0;
        while(fgets(buffer, bufferSize, inputFile) != NULL){
            printf("Line num: %d\n", line_num);
            buffer[strcspn(buffer, "\r\n")] = 0; // remove carriage return, line feed
            printf("Start: %s\n", buffer);

            // 1. Clean any weird spacing
            char* clean_spaces = NULL;
            clean_spaces = break_after(buffer);
            printf("Spaces: %s\n", clean_spaces);

            // 2. Remove any trailing comments
            char* clean_comments = NULL;
            clean_comments = remove_comments(clean_spaces);
            printf("Comments: %s\n", clean_comments);

            // 3. If the cleaned line looks like a label, add it to the symbol table.
            puts ("Label added test: START");
            if (clean_comments[0] == '(') {
                char* labels = NULL;
                labels = find_labels(clean_comments);
                printf("Labels: %s\n", labels);
                int keySearch = sTableGet(table, labels);
                printf("Searching for key '%s'...\n", labels);
                printf("Value found: %d\n", keySearch);
                if (keySearch == -1) { // if -1, key doesn't exist in table
                    line_num += 1;
                    sTablePut(table, labels, line_num);
                }
                free(labels);
                puts("Label added test: FINISH");
                continue;
            }

            // 4. Write the cleaned lines to the file
            puts("Writing to file...");
            fputs(clean_comments, outputFile);
            fputs("\n", outputFile);
            puts("Done writing.");

            // Track line number if it's not a comment and it's not a newline
            if (clean_comments[0] != '/' && clean_comments[0] != '\n'
                && clean_comments[0] != ' ' && clean_comments[0] != '\0') {
                line_num += 1;
            }

            // Memory deallocation if loop cycles completely
            free(clean_comments);
            puts("Memory deallocated. Restarting...");
        }

        puts("Done with file.");
        // Close the file
        fclose(inputFile);
        fclose(outputFile);
    }
}

// Takes an A instruction and strips off the '@' symbol for a binary conversion
static char* a_instruct(char* string) {
    // Actual size will accommodate the null terminator since it shrinks by 1
    // but leftover spaces from remove_comments() need to be factored into size
    int spaces = 0;
    int start_size = strlen(string);
    for (int i = 0; i <= start_size; i++) {
        if (string[i] == ' ') {
            spaces += 1;
        }
    }

    int end_size = start_size - spaces; // size reduction before malloc
    char* stripped = malloc(sizeof(char) * end_size);
    if (!stripped) {
        stripped = NULL;
        puts("Error: couldn't allocate memory!");
    }

    // Start at index 1 of original string to skip first character
    int counter = 1;
    while (counter < end_size) {
        stripped[counter-1] = string[counter];
        counter += 1;
    }

    // Index for the null terminator is 1 less than the size because we stripped '@'
    stripped[end_size-1] = '\0';
    return stripped;
}

//Takes multiple strings as arguments to help turn C instructions into binary
static char* build_instruct(char* dest, char a, char* comp, char* jump) {
    int instruct_sz = 17; // 16 for instructions, 1 for null terminator
    char* instruct = malloc(sizeof(char) * instruct_sz);
    int counter = 0; // reset as needed (after dest and comp loops)

    // Set the first three bits to 1
    for (int i = 0; i < 3; i++) {
        instruct[i] = '1';
    }

    // Set the a bit
    instruct[3] = a;

    // Set the comp bits
    for (int i = 4; i < 10; i++) {
        instruct[i] = comp[counter];
        counter += 1;
    }
    counter = 0;

    // Set the dest bits
    for (int i = 10; i < 13; i++) {
        instruct[i] = dest[counter];
        counter += 1;
    }
    counter = 0;

    // Set the jump bits
    for (int i = 13; i < 16; i++) {
        instruct[i] = jump[counter];
        counter += 1;
    }

    // Add a null terminator at the end
    instruct[16] = '\0';

    return instruct;
}

// Takes a destination and returns the corresponding d1-d3 bit sequence
// If a jump instruction is passed in instead, returns the null sequence
static char* dest_bits(char* string) {
    // Use null sequence to properly size all the sequences at 3 bits
    char null_seq[] = "000";
    int default_sz = strlen(null_seq);
    char* bits = malloc(sizeof(char) * (default_sz + 1));
    if (strcmp(string, "D") == 0) {
        char bit_seq[] = "010";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "M") == 0) {
        char bit_seq[] = "001";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "A") == 0) {
        char bit_seq[] = "100";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "MD") == 0) {
        char bit_seq[] = "011";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "AM") == 0) {
        char bit_seq[] = "101";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "AD") == 0) {
        char bit_seq[] = "110";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "AMD") == 0) {
        char bit_seq[] = "111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else {
        strncpy(bits, null_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    }
}

// Returns a copy of the chars in a string before a character break
static char* break_before(char* string, char break_char) {
    int str_size = strlen(string);
    int break_pos = 0;
    int no_breaks = 0;
    for (int i = 0; i <= str_size; i++) {
        if (string[i] == break_char) {
            break_pos = i;
            break;
        } else {
            no_breaks += 1;
        }
    }

    // If no breaks are found, return the string without copying it.
    if (no_breaks == str_size) {
        return string;
    }

    // Otherwise, make a copy and return it.
    char* copy = malloc(sizeof(char) * (break_pos + 1));
    if (!copy) {
        copy = NULL;
        puts("Error: couldn't allocate memory!");
    } else {
        for (int i = 0; i < break_pos; i++) {
            copy[i] = string[i];
        }
    }
    copy[break_pos] = '\0';

    return copy;
}

// Takes a comp and returns a 6 bit sequence
static char* comp_bits(char* string) {
    // Use a random sequence to properly size all the sequences at 6 bits
    char rand_seq[] = "123456";
    int default_sz = strlen(rand_seq);
    char* bits = malloc(sizeof(char) * (default_sz + 1));
    if (strcmp(string, "0") == 0) {
        char bit_seq[] = "101010";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "1") == 0) {
        char bit_seq[] = "111111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "-1") == 0) {
        char bit_seq[] = "111010";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D") == 0) {
        char bit_seq[] = "001100";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "A") == 0 || strcmp(string, "M") == 0) {
        char bit_seq[] = "110000";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "!D") == 0) {
        char bit_seq[] = "001101";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "!A") == 0 || strcmp(string, "!M") == 0) {
        char bit_seq[] = "110001";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "-D") == 0) {
        char bit_seq[] = "001111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "-A") == 0 || strcmp(string, "-M") == 0) {
        char bit_seq[] = "110011";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D+1") == 0) {
        char bit_seq[] = "011111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "A+1") == 0 || strcmp(string, "M+1") == 0) {
        char bit_seq[] = "110111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D-1") == 0) {
        char bit_seq[] = "001110";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "A-1") == 0 || strcmp(string, "M-1") == 0) {
        char bit_seq[] = "110010";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D+A") == 0 || strcmp(string, "D+M") == 0) {
        char bit_seq[] = "000010";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D-A") == 0 || strcmp(string, "D-M") == 0) {
        char bit_seq[] = "010011";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "A-D") == 0 || strcmp(string, "M-D") == 0) {
        char bit_seq[] = "000111";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D&A") == 0 || strcmp(string, "D&M") == 0) {
        char bit_seq[] = "000000";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    } else if (strcmp(string, "D|A") == 0 || strcmp(string, "D|M") == 0) {
        char bit_seq[] = "010101";
        strncpy(bits, bit_seq, default_sz);
        bits[default_sz] = '\0';
        return bits;
    }
}

// Clone of break_after() function but tweaked to help find comp instructions
static char* break_comp(char* string, char break_char) {
    int str_size = strlen(string) + 1;
    int break_pos = 0;
    for (int i = 0; i <= str_size; i++) {
        if (string[i] == break_char) {
            break_pos = i;
        }
    }

    // Allocate the memory based on the new calculated size
    int new_size = str_size - break_pos;
    char* after_copy = malloc(sizeof(char) * new_size);
    if (!after_copy) {
        after_copy = NULL;
        puts("Error: couldn't allocate memory!");
    }

    // Uses a different variable to index the copy
    // int i = break_pos + 1 to skip the actual break char
    // i < str_size in the loop because it needs to index the original string
    int counter = 0;
    for (int i = break_pos+1; i < str_size; i++) {
        after_copy[counter] = string[i];
        counter += 1;
    }

    after_copy[new_size] = '\0';
    return after_copy;
}

// Takes a comp instruction and checks for 'A' or 'M' to set the a bit to '0' or '1'
static char set_a(char* comp_instruct) {
    int comp_size = strlen(comp_instruct);
    for (int i = 0; i <= comp_size; i++) {
        if (comp_instruct[i] == 'M') {
            return '1';
        }
    }
    return '0';
}

// Takes a char representing either a destination or jump and returns jump bits
static char* jump_bits(char instruct, char* string) {
    char null_seq[] = "000";
    int default_sz = strlen(null_seq);
    char* jump = malloc(sizeof(char) * (default_sz + 1));
    printf("Instruct is: %c\n", instruct); // debugging
    printf("String is: %s\n", string); // debugging

    // Destinations return the null sequence
    if (instruct == 'D') {
        strncpy(jump, null_seq, default_sz);
        jump[default_sz] = '\0';
        return jump;
    }

    // Jumps return the proper j1-j3 bit sequence
    if (instruct == 'J') {
        if (strcmp(string, "JGT") == 0) {
            char jmp_seq[] = "001";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            puts("PASS");
            return jump;
        } else if (strcmp(string, "JEQ") == 0) {
            char jmp_seq[] = "010";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        } else if (strcmp(string, "JGE") == 0) {
            char jmp_seq[] = "011";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        } else if (strcmp(string, "JLT") == 0) {
            char jmp_seq[] = "100";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        } else if (strcmp(string, "JNE") == 0) {
            char jmp_seq[] = "101";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        } else if (strcmp(string, "JLE") == 0) {
            char jmp_seq[] = "110";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        } else if (strcmp(string, "JMP") == 0) {
            char jmp_seq[] = "111";
            strncpy(jump, jmp_seq, default_sz);
            jump[default_sz] = '\0';
            return jump;
        }
    }
    puts("No match found.");
}

// Initializes the symbol table with default values
static void sTableInit(SymbolTable* table){
    table->data = NULL;
    table->size = 0;
    table->capacity = 0;
}

// Free the symbol table with a For loop
static void sTableFree(SymbolTable* table) {
    if (table->data != NULL) {
        for (size_t i = 0; i < table->size; i++) {
            free(table->data[i].key); // free each string
        }
        free(table->data); // free the array of Symbols
        table->data = NULL;
    }
    table->size = 0;
    table->capacity = 0;
}

// Print out symbol table's properties including size, capacity, keys, and values
static void sTablePrint(const SymbolTable* table){
    printf("Size: %d  Max: %d\n", table->size, table->capacity);
    for(int i = 0; i < table->size; i++){
        printf("Key: %s | Value: %d\n", table->data[i].key, table->data[i].value);
    }
}

// Double the size of the data attribute
static void sTableGrow(SymbolTable* table){
    // Check to see if table->data is null
    // If yes, then malloc a size 1 space and adjust capacity
    if (table->data == NULL) {
        table->data = malloc(sizeof(Symbol));
        table->capacity = 1;
    } else {
        Symbol* temp = malloc(sizeof(Symbol) * (table->capacity*2));
        for (size_t i = 0; i < table->size; i++) {
            temp[i] = table->data[i];
        }

        // Deallocate the table's original data and point it to the new copy
        free(table->data);
        table->data = temp;
        table->capacity = table->capacity * 2;
    }
}

// Appends the new value to the end of the data array
static int sTablePut(SymbolTable* table, char* key, int value){
    // If data == NULL, malloc space for a Symbol and increase capacity
    if (table->data == NULL) {
        sTableGrow(table);
    }

    // Check to see if the key already exists in table->data
    for (size_t i = 0; i < table->size; i++) {
        if (strcmp(table->data[i].key, key) == 0) {
            return -1;
        }
    }

    if (table->size == table->capacity) {
        sTableGrow(table);
    }

    // Malloc space for the key, value pairs
    table->data[table->size].key = malloc(sizeof(char) * strlen(key)+1);

    // Copy key, value pair into the new memory and resize table
    snprintf(table->data[table->size].key, strlen(key)+1, "%s", key);
    table->data[table->size].value = value;
    table->size++;
    return 0;
}

 /*
Looks through the table for a key
Returns the key's value if found, -1 if not
*/
static int sTableGet(const SymbolTable* table, const char* key){
    for (size_t i = 0; i < table->size; i++) {
        if (strcmp(table->data[i].key, key) == 0) {
            return table->data[i].value;
        }
    }
    return -1;
}

// Identifies if a string is empty, a comment, or some type of instruction
static char* find_labels(char* string) {
    int str_size = strlen(string);
    int label_start = 0;
    int label_parens = 2; // labels will have 2 parentheses

    // Find the start and end of the label string
    if (string[0] == '(') {
        label_start += 1;
    }

    // Allocate space for the label
    int label_size = str_size - label_parens;
    char* label = malloc(sizeof(char) * label_size);
    if (!label) {
        label = NULL;
        puts("Error: couldn't allocate memory!");
    }

    // Start indexing at 1 to skip the first paren
    int counter = 0;
    while (string[label_start] != ')') {
        label[counter] = string[label_start];
        counter += 1;
        label_start += 1;
    }
    label[label_size] = '\0';
    printf("Label is: %s\n", label);

    return label;
}
