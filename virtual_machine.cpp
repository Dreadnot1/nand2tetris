#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// Command types
enum class CommandType {
    C_ARITHMETIC,
    C_PUSH,
    C_POP,
    C_LABEL,
    C_GOTO,
    C_IF,
    C_FUNCTION,
    C_RETURN,
    C_CALL
};

// Parser - Reads a .vm file and gives access to its commands one at a time.
class Parser {
public:
    // Opens the input file and reads every command into `commands' like {"push", "constant", "7"}.
    Parser(const std::string& filename) {
        std::ifstream in(filename);
        if (!in) {
            throw std::runtime_error("Cannot open input file: " + filename);
        }

        std::string line;
        while (std::getline(in, line)) {
            // Strip any comment: everything from "//" to the end of the line.
            size_t commentStart = line.find("//");
            if (commentStart != std::string::npos) {
                line.erase(commentStart);
            }

            // Split what is left into tokens. Skip lines with no tokens
            // (blank lines and comment-only lines).
            std::vector<std::string> tokens = splitWhitespace(line);
            if (!tokens.empty()) {
                commands.push_back(tokens);
            }
        }
    }

    // Are there more commands in the input?
    bool hasMoreLines() const {
        return next < commands.size();
    }

    // Reads the next command and makes it the current command.
    void advance() {
        tokens = commands[next];
        next++;

        // Uncomment to show all the tokens being read
        for (size_t i = 0; i < tokens.size(); i++) {
            std::cout << tokens[i] << std::endl;
        }
    }

    // Returns the type of the current command.
    // All arithmetic/logical commands (add, sub, neg, eq, gt, lt,
    // and, or, not) return C_ARITHMETIC.
    CommandType commandType() const {
        std::string curr = tokens[0];
        if (curr == "add" || curr == "sub" || curr == "neg"
            || curr == "eq" || curr == "gt" || curr == "lt"
            || curr == "and" || curr == "or" || curr == "not") {
            return CommandType::C_ARITHMETIC;
        } else if (curr == "push") {
            return CommandType::C_PUSH;
        } else if (curr == "pop") {
            return CommandType::C_POP;
        } else if (curr == "label") {
            return CommandType::C_LABEL;
        } else if (curr == "goto") {
            return CommandType::C_GOTO;
        } else if (curr == "if-goto") {
            return CommandType::C_IF;
        } else if (curr == "function") {
            return CommandType::C_FUNCTION;
        } else if (curr == "call") {
            return CommandType::C_CALL;
        } else if (curr == "return") {
            return CommandType::C_RETURN;
        }
    }

    // Returns the first argument of the current command.
    // For C_ARITHMETIC, returns the command itself (e.g. "add").
    std::string arg1() const {
        if (commandType() == CommandType::C_ARITHMETIC || commandType() == CommandType::C_RETURN) {
            return tokens[0];
        } else if (   commandType() == CommandType::C_PUSH
                   || commandType() == CommandType::C_POP
                   || commandType() == CommandType::C_LABEL
                   || commandType() == CommandType::C_GOTO
                   || commandType() == CommandType::C_IF
                   || commandType() == CommandType::C_FUNCTION
                   || commandType() == CommandType::C_CALL) {
            return tokens[1];
        }
        return "";
    }

    // Returns the second argument of the current command.
    // Only call for C_PUSH, C_POP, C_FUNCTION, or C_CALL.
    int arg2() const {
        // Hint: std::stoi converts a std::string to an int.
        return std::stoi(tokens[2]);
    }

private:
    std::vector<std::vector<std::string>> commands;  // every command in the file, as tokens
    size_t next = 0;                                 // index of the next command to read
    std::vector<std::string> tokens;                 // tokens of the current command

    // Splits a line on whitespace: "push constant 7" -> {"push", "constant", "7"}.
    // Any amount of spaces or tabs counts as one separator, and a trailing
    // '\r' from Windows line endings is dropped automatically.
    static std::vector<std::string> splitWhitespace(const std::string& line) {
        std::istringstream iss(line);
        std::vector<std::string> result;
        std::string word;
        while (iss >> word) {
            result.push_back(word);
        }
        return result;
    }
};

// CodeWriter - Writes Hack assembly code for each VM command to the output file.
class CodeWriter {
public:
    // Opens the output file and gets ready to write into it.
    // Also saves the file's base name ("Foo" for "path/to/Foo.asm"), which
    // the static segment needs: static 3 in Foo.vm becomes the symbol Foo.3.
    CodeWriter(const std::string& filename) {
        out.open(filename);
        if (!out) {
            throw std::runtime_error("Cannot open output file: " + filename);
        }
        fileName = fs::path(filename).stem().string();

        // Label counters all set to 0
        eq_counter = 0;
        gt_counter = 0;
        lt_counter = 0;
        ret_counter = 0;
    }

    // Writes the assembly code for the given arithmetic/logical command.
    // Write assembly with:  out << "@SP\n";
    // Tip: writing the VM command as a comment first (out << "// add\n";)
    // makes the .asm file much easier to debug in the CPU Emulator.
    void writeArithmetic(const std::string& command) {
        // Hint: eq, gt and lt need jump labels that are unique across
        // the whole file. A counter member works well.
        std::cout << "writeArithmetic got " << command << std::endl;
        if (command == "add") {
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nM=D+M\n";
        } else if (command == "sub") {
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nM=M-D\n";
        } else if (command == "neg") {
            out << "@SP\nA=M-1\nM=-M\n";
        } else if (command == "eq") {
            std::string eq_label = "(EQ" + std::to_string(eq_counter) + ")";
            std::string eq_end_label = "(EQEND" + std::to_string(eq_counter) + ")";
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nD=M-D\n";
            out << "@EQ";
            out << std::to_string(eq_counter);
            out << "\n";
            out << "D;JEQ\n@SP\nA=M-1\nM=0\n";
            out << "@EQEND";
            out << std::to_string(eq_counter);
            out << "\n";
            out << "0;JMP\n";
            out << eq_label;
            out << "\n";
            out << "@SP\nA=M-1\nM=-1\n";
            out << eq_end_label;
            out << "\n";
            eq_counter += 1;
        } else if (command == "gt") {
            std::string gt_label = "(GT" + std::to_string(gt_counter) + ")";
            std::string gt_end_label = "(GTEND" + std::to_string(gt_counter) + ")";
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nD=M-D\n";
            out << "@GT";
            out << std::to_string(gt_counter);
            out << "\n";
            out << "D;JGT\n@SP\nA=M-1\nM=0\n";
            out << "@GTEND";
            out << std::to_string(gt_counter);
            out << "\n";
            out << "0;JMP\n";
            out << gt_label;
            out << "\n";
            out << "@SP\nA=M-1\nM=-1\n";
            out << gt_end_label;
            out << "\n";
            gt_counter += 1;
        } else if (command == "lt") {
            std::string lt_label = "(LT" + std::to_string(lt_counter) + ")";
            std::string lt_end_label = "(LTEND" + std::to_string(lt_counter) + ")";
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nD=M-D\n";
            out << "@LT";
            out << std::to_string(lt_counter);
            out << "\n";
            out << "D;JLT\n@SP\nA=M-1\nM=0\n";
            out << "@LTEND";
            out << std::to_string(lt_counter);
            out << "\n";
            out << "0;JMP\n";
            out << lt_label;
            out << "\n";
            out << "@SP\nA=M-1\nM=-1\n";
            out << lt_end_label;
            out << "\n";
            lt_counter += 1;
        } else if (command == "and") {
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nM=D&M\n";
        } else if (command == "or") {
            out << "@SP\nM=M-1\nA=M\nD=M\nA=A-1\nM=D|M\n";
        } else if (command == "not") {
            out << "@SP\nA=M-1\nM=!M\n";
        }
    }

    // Writes the assembly code for a push or pop command.
    // segment is one of: constant, local, argument, this, that,
    // pointer, temp, static.
    void writePushPop(CommandType command, const std::string& segment, int index) {
        std::cout << "pushPop got ";
        std::cout << segment << " " << index << std::endl;
        if (command == CommandType::C_PUSH) {
            if (segment == "constant") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "local") {
                out << "@LCL\nD=M\n@";
                out << index;
                out << "\n";
                out << "A=D+A\nA=M\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "argument") {
                out << "@ARG\nD=M\n@";
                out << index;
                out << "\n";
                out << "A=D+A\nA=M\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "this") {
                out << "@THIS\nD=M\n@";
                out << index;
                out << "\n";
                out << "A=D+A\nA=M\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "that") {
                out << "@THAT\nD=M\n@";
                out << index;
                out << "\n";
                out << "A=D+A\nA=M\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "pointer") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@3\nA=D+A\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "temp") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@5\nA=D+A\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            } else if (segment == "static") {
                out << "@";
                out << fileName;
                out << ".";
                out << index;
                out << "\n";
                out << "D=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n";
            }
        } else if (command == CommandType::C_POP) {
            if (segment == "local") { // no pop constant so start with local
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@LCL\nD=D+M\n@R13\nM=D\n@SP\nM=M-1\nA=M\nD=M\n@R13\nA=M\nM=D\n";
            } else if (segment == "argument") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@ARG\nD=D+M\n@R13\nM=D\n@SP\nM=M-1\nA=M\nD=M\n@R13\nA=M\nM=D\n";
            } else if (segment == "this") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@THIS\nD=D+M\n@R13\nM=D\n@SP\nM=M-1\nA=M\nD=M\n@R13\nA=M\nM=D\n";
            } else if (segment == "that") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n@THAT\nD=D+M\n@R13\nM=D\n@SP\nM=M-1\nA=M\nD=M\n@R13\nA=M\nM=D\n";
            } else if (segment == "pointer") {
                // Test case: pop pointer 3 with following memory values:
                // Start: RAM[0]=259, RAM[258]=100 (top of the stack)
                // End: RAM[0]=258, RAM[6]=100
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n"; // D = 3
                out << "@3\n"; // A = 3
                out << "D=D+A\n"; // D = 3 + 3 = 6 (where we want to store value)
                out << "@R13\n"; // RAM[13]=6 (save for later in code)
                out << "M=D\n"; // save that memory location from D into R13
                out << "@SP\n"; // @259
                out << "M=M-1\n"; // M = 258 (move the stack pointer down 1)
                out << "A=M\n"; // A = RAM[258] (to pop the top of the stack)
                out << "D=M\n"; // D = 100 (store value at RAM[258] into D)
                out << "@R13\n"; // Go back to R13
                out << "A=M\n"; // A = RAM[13]=6 (retrieve memory location from earlier)
                out << "M=D\n"; // RAM[6]=100
            } else if (segment == "temp") {
                out << "@";
                out << index;
                out << "\n";
                out << "D=A\n";
                out << "@5\n";
                out << "D=D+A\n";
                out << "@R13\n";
                out << "M=D\n";
                out << "@SP\n";
                out << "M=M-1\n";
                out << "A=M\n";
                out << "D=M\n";
                out << "@R13\n";
                out << "A=M\n";
                out << "M=D\n";
            } else if (segment == "static") {
                // Test: pop static 5
                out << "@";
                out << fileName;
                out << ".";
                out << index;
                out << "\n";
                out << "D=A\n"; // D=5
                out << "@R13\n";
                out << "M=D\n";
                out << "@SP\n";
                out << "M=M-1\n";
                out << "A=M\n";
                out << "D=M\n"; // D=former top of stack
                out << "@R13\n";
                out << "A=M\n"; // A=5
                out << "M=D\n"; // RAM[5]=former top of stack
            }
        }
    }

    // Read a line and turn it into a label
    // label example -> (example)
    void writeLabel(CommandType command, const std::string& label) {
        if (command == CommandType::C_LABEL) {
            out << "(" + label + ")\n";
        }
    }

    // Reads a goto command and turns the line into assembly + adds a jump
    // goto example -> @example
    void writeGoto(CommandType command, const std::string& location) {
        if (command == CommandType::C_GOTO) {
            out << "@" + location;
            out << "\n";
            out << "0;JMP";
            out << "\n";
        }
    }

    // Read a line and turn it into if-goto assembly instructions
    void writeIfGoto(CommandType command, const std::string& location) {
        if (command == CommandType::C_IF) {
            out << "@SP\nAM=M-1\nD=M\n";
            out << "@" + location;
            out << "\n";
            out << "D;JNE\n";
        }
    }

    // Turn a function command into assembly instructions
    void writeFunction(CommandType command, const std::string& f_name, int index) {
        if (command == CommandType::C_FUNCTION) {
            out << "(" + f_name + ")\n";
            for (int i = 0; i < index; i++) {
                // push constant 0 a number of times equal to the index
                // for example: function coolBeans 5 should run this loop 5 times
                writePushPop(CommandType::C_PUSH, "constant", 0);
            }
        }
    }

    // Turn a call command into a bunch of assembly instructions
    void writeCall(CommandType command, const std::string& f_name, int index) {
        std::string ret_addr = "return-address" + std::to_string(ret_counter);
        if (command == CommandType::C_CALL) {
            out << "@" + ret_addr;
            out << "\nD=A\n@SP\nA=M\nM=D\n@SP\nM=M+1\n"; // push return address to stack
            out << "@LCL\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n"; // push value in LCL
            out << "@ARG\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n"; // push value in ARG
            out << "@THIS\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n"; // push value in THIS
            out << "@THAT\nD=M\n@SP\nA=M\nM=D\n@SP\nM=M+1\n"; // push value in THAT
            out << "@"; // recalc ARG with following two lines
            out << index;
            out << "\nD=A\n@5\nD=D+A\n@SP\nD=M-D\n@ARG\nM=D\n";
            out << "@SP\nD=M\n@LCL\nM=D\n"; // set LCL = SP
            out << "@" + f_name + "\n0;JMP\n"; // goto function name
            writeLabel(CommandType::C_LABEL, ret_addr); // write the return label
            ret_counter += 1;
        }
    }

    // Turn a return command into a bunch of assembly instructions (reverse call)
    void writeReturn(const std::string& command) {
        if (command == "return") {
            out << "@LCL\nD=M\n@R13\nM=D\n"; // set temp var (R13) to value of LCL
            out << "@5\nA=D-A\nD=M\n@R14\nM=D\n"; // put return-address in temp var (R14)
            out << "@SP\nAM=M-1\nD=M\n@ARG\nA=M\nM=D\n"; // reposition return val for caller
            out << "D=A\n@SP\nM=D+1\n"; // restore SP of the caller
            out << "@R13\nAM=M-1\nD=M\n@THAT\nM=D\n"; // restore THAT of the caller
            out << "@R13\nAM=M-1\nD=M\n@THIS\nM=D\n"; // restore THIS of the caller
            out << "@R13\nAM=M-1\nD=M\n@ARG\nM=D\n"; // restore ARG of the caller
            out << "@R13\nAM=M-1\nD=M\n@LCL\nM=D\n"; // restore LCL of the caller
            out << "@R14\nA=M\n0;JMP\n"; // goto return-address
        }
    }

    // Closes the output file.
    void close() {
        // Hint: consider ending the program with an infinite loop,
        // then call out.close().
        out << "(END)\n";
        out << "@END\n";
        out << "0;JMP";
        out.close();
    }

private:
    std::ofstream out;     // the .asm output file
    std::string fileName;  // base name of the file, e.g. "Foo" (for static variables)

    // counters for labels
    int eq_counter;
    int gt_counter;
    int lt_counter;
    int ret_counter;
};

// main
int main() {
    std::cout << "Enter the .vm file to translate: ";
    std::string inputName;
    std::getline(std::cin, inputName);

    fs::path inputPath = inputName;
    if (inputPath.extension() != ".vm") {
        std::cerr << "Error: input file must have a .vm extension\n";
        return 1;
    }

    fs::path outputPath = inputPath;
    outputPath.replace_extension(".asm");

    try {
        Parser parser(inputPath.string());
        CodeWriter writer(outputPath.string());

        while (parser.hasMoreLines()) {
            parser.advance();

            switch (parser.commandType()) {
                case CommandType::C_ARITHMETIC:
                    std::cout << "Found arithmetic" << std::endl;
                    writer.writeArithmetic(parser.arg1());
                    break;
                case CommandType::C_PUSH:
                case CommandType::C_POP:
                    std::cout << "Found push or pop" << std::endl;
                    writer.writePushPop(parser.commandType(), parser.arg1(), parser.arg2());
                    break;
                case CommandType::C_LABEL:
                    std::cout << "Found label" << std::endl;
                    writer.writeLabel(parser.commandType(), parser.arg1());
                    break;
                case CommandType::C_GOTO:
                    std::cout << "Found goto" << std::endl;
                    writer.writeGoto(parser.commandType(), parser.arg1());
                    break;
                case CommandType::C_IF:
                    std::cout << "Found if-goto" << std::endl;
                    writer.writeIfGoto(parser.commandType(), parser.arg1());
                    break;
                case CommandType::C_FUNCTION:
                    std::cout << "Found function" << std::endl;
                    writer.writeFunction(parser.commandType(), parser.arg1(), parser.arg2());
                    break;
                case CommandType::C_CALL:
                    std::cout << "Found call" << std::endl;
                    writer.writeCall(parser.commandType(), parser.arg1(), parser.arg2());
                    break;
                case CommandType::C_RETURN:
                    std::cout << "Found return" << std::endl;
                    writer.writeReturn(parser.arg1());
                    break;
                default:
                    // this comes later
                    throw std::runtime_error("Command not supported yet: " + parser.arg1());
            }
        }

        writer.close();
        std::cout << "Wrote " << outputPath.string() << '\n';
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }

    return 0;
}
