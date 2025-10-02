#include <cstring>
#include <fstream>
#include <iostream>

// errors code
enum class ExitCode {
    kSuccess = 1,
    kNonExestingKeyInTemplate,
    kArgumentConsoleError,
    kIoError,
    kTemplateSyntaxError,
    kOtherError
};

// sizes of smth
const size_t kBufferSize = 512;
const size_t kMaxLineLength = 100 + 1;
const size_t kMaxFilePathLength = 260 + 1;
const size_t kMaxKeyValueNumber = 1024 * 2;
// terminal arguments names
const char kArgumentNameTemplateShort[] = "-t";
const char kArgumentNameTemplateFull[] = "--template";
const char kArgumentNameOutputShort[] = "-o";
const char kArgumentNameOutputFull[] = "--output";
const char kArgumentNameDataShort[] = "-d";
const char kArgumentNameDataFull[] = "--data";
// other consts
const char kAllowedCharacters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNO" \
"PQRSTUVWXYZ0123456789_";


// write string to char (in ParseArguments)
void GetSecondPartOfArgumentLine(char** s1, char* s2) {
    int i = 0;
    for (; i < std::strlen(*s1) && (*s1)[i] != '='; ++i) {}

    i ++;
    int j = 0;
    for (; i < std::strlen(*s1) && j < kMaxLineLength; ++i, ++j) {
        s2[j] = (*s1)[i];
    }
    s2[j] = '\0';
}

// parse arguments from terminal
ExitCode ParseArguments(int argc, char** argv,
     char* template_path, char* data_path, char* output_path) {
    if (argc < 3) {
        std::cerr << "not enough arguments" << '\n';
        return ExitCode::kArgumentConsoleError;
    }
    // end strings, becauese sometimes show strings not empty
    template_path[0] = '\0';
    data_path[0] = '\0';
    output_path[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        argv++;
        if (
            std::strstr(*argv, kArgumentNameTemplateShort)
            || std::strstr(*argv, kArgumentNameTemplateFull)
        ) {
            GetSecondPartOfArgumentLine(argv, template_path);
        }
        if (
            std::strstr(*argv, kArgumentNameDataShort)
            || std::strstr(*argv, kArgumentNameDataFull)
        ) {
            GetSecondPartOfArgumentLine(argv, data_path);
        }
        if (
            std::strstr(*argv, kArgumentNameOutputShort)
            || std::strstr(*argv, kArgumentNameOutputFull)
        ) {
            GetSecondPartOfArgumentLine(argv, output_path);
        }
    }

    if (std::strlen(template_path) == 0 || std::strlen(data_path) == 0) {
        std::cerr << "Not all required arguments: no template path or data path" << '\n';
        return ExitCode::kArgumentConsoleError;
    }
    return ExitCode::kSuccess;
}

// try to open files
ExitCode OpenFiles(
    std::ifstream& template_file, 
    std::ifstream& data_file, std::ofstream& output_file,
    const char* template_path, const char* data_path, const char* output_path
    ) {
    template_file.open(template_path);
    if (!template_file.is_open()) {
        std::cerr << "Can't open template file: " << template_path << '\n';
        return ExitCode::kIoError;
    }

    data_file.open(data_path);
    if (!data_file.is_open()) {
        std::cerr << "Can't open data file: " << data_path << '\n';
        return ExitCode::kIoError;
    }

    if (std::strlen(output_path) == 0) {
        return ExitCode::kSuccess;
    }
    output_file.open(output_path);
    if (!output_file.is_open()) {
        std::cerr << "Can't open output file: " << output_path << '\n';
        return ExitCode::kIoError;
    }
    return ExitCode::kSuccess;
}

// check if symbol is allowed
bool IsSymbolAllowed(char symbol) {
    for (int i = 0; i < std::strlen(kAllowedCharacters); ++i) {
        if (symbol == kAllowedCharacters[i]) {
            return true;
        }
    }
    return false;
}

struct SimpleCharVector {
    char line[kMaxLineLength];
    int length = 0;
};
void WriteNewToSchVector(SimpleCharVector& vec, char character) {
    vec.line[vec.length] = character;
    vec.length++;
}
void ClearSchVector(SimpleCharVector& vec) {
    for (int i = 0; i < kMaxLineLength; ++i) {
        vec.line[i] = '\0';
    }
    vec.length = 0;
}

void EquateCharArrays(char* from, size_t from_length, char* to) {
    for (int i = 0; i < from_length; ++i) {
        to[i] = from[i];
    }
    to[from_length] = '\0';
}

struct ProcessingData {
    char buffer[kBufferSize];
    bool comment = false;
    int i = 0;
    SimpleCharVector key;
    int& key_number;
    char (&key_value)[kMaxKeyValueNumber][kMaxLineLength];
    char last_buffer_character = '\0';
    int line_number = 1;
    bool looking_for_eq = false; 
    bool reading_key = true;
    bool reading_value = false;
    int scanned = 0;
    SimpleCharVector value;
};

ExitCode ProcessDataComments(ProcessingData& d, bool& to_continue) {
    to_continue = 0;
    if ((d.buffer[d.i] == '#' 
        || d.i < d.scanned - 1 && d.buffer[d.i] == '/' && d.buffer[d.i + 1] == '/' 
        || d.i == 0 && d.buffer[d.i] == '/' && d.last_buffer_character == '/')
        && d.key.length == 0 && d.value.length == 0 && !d.looking_for_eq) {
            d.comment = true;
            d.reading_key = false;
    }
    
    if (d.i == 0 && d.last_buffer_character == '/' && d.buffer[d.i] != '/') {
        // comment didn't start, so error
        std::cerr << "syntax error in " << d.line_number 
        << " line: / isn't comment" << std::endl;
        return ExitCode::kOtherError;
    }

    if (d.comment) {
        if (d.buffer[d.i] == '\n') {
            d.comment = false;
            d.reading_key = true;
        }
        to_continue = 1;
    }
    else if (d.i == d.scanned - 1 && d.buffer[d.i] == '/') {
        // start of new comment
        to_continue = 1;
    }
    return ExitCode::kSuccess;
}

ExitCode ReadDataKey(ProcessingData& d, bool& to_continue) {
    to_continue = 0;
    if (d.reading_key) {
        if ((d.buffer[d.i] == ' ' || d.buffer[d.i] == '\n') && d.key.length == 0) {
            to_continue = 1;
            return ExitCode::kSuccess;
        };
        // spaces before key
        if (d.buffer[d.i] == ' ' || d.buffer[d.i] == '=') {
            // after - key end
            d.reading_key = false;
            if (d.buffer[d.i] == ' ') d.looking_for_eq = true;
            if (d.buffer[d.i] == '=') d.reading_value = true;
            to_continue = 1;
            return ExitCode::kSuccess;
        }

        if (!IsSymbolAllowed(d.buffer[d.i])) {
            std::cerr << "Incorrect symbol " << d.buffer[d.i] 
            << " in " << d.line_number << " line" << '\n';
            return ExitCode::kOtherError;
        }
        WriteNewToSchVector(d.key, d.buffer[d.i]);
    }
    return ExitCode::kSuccess;
}

ExitCode LookForEqualence(ProcessingData& d, bool& to_continue) {
    to_continue = 0;
    if (d.looking_for_eq) {
        if (d.buffer[d.i] == '=') {
            d.looking_for_eq = false;
            d.reading_value = true;

            to_continue = true;
            return ExitCode::kSuccess;
        }
        if (d.buffer[d.i] != ' ') {
            std::cerr << "syntax error in data file: character " << d.buffer[d.i] << " between key and =" 
            << " in " << d.line_number << " line" << '\n';
            return ExitCode::kOtherError;
        }
    }
    return ExitCode::kSuccess;
}

ExitCode ReadDataValue(ProcessingData& d, bool& to_continue) {
    if (d.reading_value) {
        if (d.buffer[d.i] == ' ' && d.value.length == 0) {
            to_continue = 1;
            return ExitCode::kSuccess;
        }
        if (d.buffer[d.i] == ' ' && d.value.length || d.buffer[d.i] == '\n'
        || d.i == d.scanned - 1 && d.scanned < kBufferSize) {
            d.reading_value = false;
            if (d.buffer[d.i] == '\n') d.reading_key = true;
            if (d.buffer[d.i] != ' ' && d.buffer[d.i] != '\n') {
                if (!IsSymbolAllowed(d.buffer[d.i])) {
                    std::cerr << "Incorrect symbol " << d.buffer[d.i] 
                    << " in line " << d.line_number << '\n';
                    return ExitCode::kOtherError;
                }
                WriteNewToSchVector(d.value, d.buffer[d.i]);
            }
            d.key_number++;

            EquateCharArrays(d.key.line, d.key.length, d.key_value[d.key_number * 2]);
            EquateCharArrays(d.value.line, d.value.length, d.key_value[d.key_number * 2 + 1]);

            ClearSchVector(d.key);
            ClearSchVector(d.value);

            to_continue = 1;
            return ExitCode::kSuccess;
        }
        if (!IsSymbolAllowed(d.buffer[d.i])) {
            std::cerr << "Incorrect symbol " << d.buffer[d.i] 
            << " in " << d.line_number << " line" << std::endl;
            return ExitCode::kOtherError;
        }
        WriteNewToSchVector(d.value, d.buffer[d.i]);
    }
    return ExitCode::kSuccess;
}

ProcessingData InitializeDataStructure(
    char (&key_value)[kMaxKeyValueNumber][kMaxLineLength],
    int& key_number
) {
    return {
        .key_number = key_number,
        .key_value = key_value,
    };
}

ExitCode ReadData(std::ifstream& file, 
    char (&key_value)[kMaxKeyValueNumber][kMaxLineLength],
    int& key_number) {
    key_number = -1;

    ProcessingData data = InitializeDataStructure(key_value, key_number);

    while (data.scanned = file.readsome(data.buffer, kBufferSize)) {
        for (data.i = 0; data.i < data.scanned; ++data.i) {
            if (data.buffer[data.i] == '\n') {
                data.line_number++;
            }
            bool to_continue = 0;
            ExitCode cooment_error = ProcessDataComments(data, to_continue);
            if (cooment_error != ExitCode::kSuccess) {
                return cooment_error;
            }
            if (to_continue) continue;
            
            ExitCode reading_key_error = ReadDataKey(data, to_continue);
            if (reading_key_error != ExitCode::kSuccess) {
                return reading_key_error;
            }
            if (to_continue) continue;
            
            ExitCode looking_for_eq_error = LookForEqualence(data, to_continue);
            if (looking_for_eq_error != ExitCode::kSuccess) {
                return looking_for_eq_error;
            }
            if (to_continue) continue;
            

            ExitCode reading_value_error = ReadDataValue(data, to_continue);
            if (reading_key_error != ExitCode::kSuccess) {
                return reading_key_error;
            } 
            if (to_continue) continue;

           if (data.buffer[data.i] == '\n') {
                data.reading_key = true;
            }
        }
        data.last_buffer_character = data.buffer[data.scanned - 1];
    }
    if (data.key.length || data.value.length) {
        std::cerr << "Not finished data: key or value not ended (saved)";
        return ExitCode::kOtherError;
    }
    return ExitCode::kSuccess;
}


void OutputTemplate(std::ofstream& out, const char character) {
    if (out.is_open()) {
        out << character;
        return;
    }
    std::cout << character;
}

void OutputCharacters(std::ofstream& out, const char* line) {
    for (int i = 0; line[i] != '\0'; ++i) {
        OutputTemplate(out, line[i]);
    }
}

// find key from key_value massive and print it
ExitCode FindKey(std::ofstream& out, char* key, int key_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    if (std::strlen(key) == 0) {
        std::cerr << "empty key\n";
        return ExitCode::kTemplateSyntaxError;
    }

    for (int j = key_num * 2; j >= 0; j -= 2) {
        if (std::strcmp(key_value[j], key) == 0) {
            OutputCharacters(out, key_value[j + 1]);
            return ExitCode::kSuccess;
        }
    }
    std::cerr << "non existing key " << key << " in template\n";
    return ExitCode::kNonExestingKeyInTemplate;
}

struct CloseScopeTemplateData {
    char* buffer;
    int& i;
    bool& reading_scopes;
    bool& closing_scopes;
    char* key;
    int& key_ind;
};

// ExitCode CloseScopesTemplate(CloseScopeTemplateData data) {
//     if (data.buffer[data.i] == '}' && data.reading_scopes) {
//         if (!data.closing_scopes) {
//             data.closing_scopes = true;
//             continue;
//         }
//         data.closing_scopes = false;
//         data.reading_scopes = false;
//         // ready key
    
//         // find key and print it
//         ExitCode find_key_error = FindKey(data.key, key_value_num, key_value);
//         if (find_key_error != ExitCode::kSuccess) {
//             return find_key_error;
//         }

//         key[0] = '\0';  // clear key
//         key_ind = 0;
//         continue;
//     }

//     if (closing_scopes) {
//         std::cerr << "} isn't closing variable";
//         return ExitCode::kTemplateSyntaxError;
//     }
// }


ExitCode ReadKeyTemplate(std::ifstream& file, std::ofstream& out, const int key_value_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {

    bool reading_scopes = false;
    bool reading_key = false;
    bool closing_scopes = false;  // signal, we find }, next must be }
    
    char key[kMaxLineLength];
    int key_ind = 0;
    key[0] = '\0';
    char buffer[kBufferSize];
    char two_last_buffer_symbols[3] = {'\0', '\0', '\0'};
    while (int scanned = file.readsome(buffer, kBufferSize)) {
        for (int i = 0; i < scanned; ++i) {
            if (buffer[i] == '}' && reading_scopes) {
                if (!closing_scopes) {
                    closing_scopes = true;
                    continue;
                }
                closing_scopes = false;
                reading_scopes = false;
                // ready key
            
                // find key and print it
                ExitCode find_key_error = FindKey(out, key, key_value_num, key_value);
                if (find_key_error != ExitCode::kSuccess) {
                    return find_key_error;
                }

                key[0] = '\0';  // clear key
                key_ind = 0;
                continue;
            }
            if (closing_scopes) {
                std::cerr << "} isn't closing variable";
                return ExitCode::kTemplateSyntaxError;
            }

            // last 2 {{
            if (i == scanned - 2 && buffer[i] == '{' && buffer[i + 1] == '{') {
                continue;
            }
            if (i == scanned - 1 && buffer[i] == '{') {
                continue;
            }
            
            /* scopes variants
                {{_
                _{{_
            */

            // find first {
            // if we catch { it's not buffer's end because we catch it above
            // if w catch { in i + 1 it's not end too
            
            if (i == 0 && buffer[i] == '{' && two_last_buffer_symbols[1] == '{' && buffer[i + 1] != '{') {
                reading_scopes = true;
                i += 1; // skip current {
                if (two_last_buffer_symbols[0] == '{') {
                    OutputCharacters(out, two_last_buffer_symbols);
                }
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
            }
            else if (i == 0 && buffer[i] != '{' && std::strcmp(two_last_buffer_symbols, "{{") == 0) {
                if (reading_scopes) {
                    std::cerr << "syntax";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = true;
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
                // !!! maybe error 
            } else if (i == 0 && !reading_scopes) {
                if (std::strcmp(two_last_buffer_symbols, "{{") == 0) {
                OutputCharacters(out, two_last_buffer_symbols);
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
                }
                else if (two_last_buffer_symbols[1] == '{') {
                    OutputTemplate(out, two_last_buffer_symbols[1]);
                    two_last_buffer_symbols[0] = '\0';
                    two_last_buffer_symbols[1] = '\0';
                }
            }

            if (buffer[i] == '{' && buffer[i + 1] == '{' && buffer[i + 2] != '{') {
                if (reading_scopes) {
                    std::cerr << "syntax";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = true;
                i += 2; // the next is {{, so skip it to read key
            } 
            
            
            if (reading_scopes) {
                if (buffer[i] == ' ') {
                    if (reading_key) {
                        reading_key = false;
                    }
                    continue;
                }
                // stopped reading but get symbol
                if (!reading_key && key_ind) {
                    std::cerr << "syntax";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_key = true;
                if (!IsSymbolAllowed(buffer[i])) {
                    std::cerr << "Incorrect symbol " << buffer[i] << " in template, line:" << buffer << "|\n";
                    return ExitCode::kNonExestingKeyInTemplate;
                }
                
                key[key_ind] = buffer[i];
                key_ind++;
                key[key_ind] = '\0';
            }

            // common symbols
            if (!reading_scopes) {
                OutputTemplate(out, buffer[i]);
            }
        }

        two_last_buffer_symbols[0] = buffer[scanned - 2];
        two_last_buffer_symbols[1] = buffer[scanned - 1];
    }
    if (two_last_buffer_symbols == "{{") {
        std::cerr << "{{ in file's end";
        return ExitCode::kTemplateSyntaxError;
    }
    return ExitCode::kSuccess;
}


int main(int argc, char** argv){
    char template_path[kMaxFilePathLength];
    char data_path[kMaxFilePathLength];
    char output_path[kMaxFilePathLength];

    ExitCode argument_process_code = ParseArguments(argc, argv, template_path,
        data_path, output_path);
    if (argument_process_code != ExitCode::kSuccess) {
        return static_cast<int>(argument_process_code);
    }

	std::ifstream template_file, data_file;
    std::ofstream output_file;

    ExitCode files_open_code = OpenFiles(template_file, data_file, output_file,
        template_path, data_path, output_path);
    if (files_open_code != ExitCode::kSuccess) {
        return static_cast<int>(files_open_code);
    }

    char key_value[kMaxKeyValueNumber][kMaxLineLength];
    int key_number = 0;
    ExitCode process_data_code = ReadData(data_file, key_value, key_number);
    if (process_data_code != ExitCode::kSuccess) {
        std::cerr << "ERROR during reading data file\n";
        return static_cast<int>(process_data_code);
    }

    ExitCode process_template_code = ReadKeyTemplate(template_file, output_file, 
        key_number, key_value);
    if (process_template_code != ExitCode::kSuccess) {
        return static_cast<int>(process_template_code);
    }

    template_file.close();
    data_file.close();
    return 0;
}
