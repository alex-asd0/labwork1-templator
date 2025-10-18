#include <cstring>
#include <fstream>
#include <iostream>

// errors code
enum class ExitCode {
    kSuccess = 0,
    kNonExistingKeyInTemplate,
    kArgumentConsoleError,
    kIoError,
    kTemplateSyntaxError,
    kOtherError
};

// sizes of smth
const size_t kBufferSize = 512;
const size_t kMaxLineLength = 100 + 1;
const size_t kMaxFilePathLength = 260 + 1;
const size_t kMaxKeyValueNumber = 1024;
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

struct KeyValue {
    char keys[kMaxKeyValueNumber][kMaxLineLength];
    char values[kMaxKeyValueNumber][kMaxLineLength];
    int key_num = -1;
};

struct Files {
    std::ifstream data;
    char data_path[kMaxFilePathLength];
    std::ofstream output;
    char output_path[kMaxFilePathLength];
    std::ifstream template_file;
    char template_path[kMaxFilePathLength];
};

// write string to char (in ParseArguments)
void GetSecondPartOfArgumentLine(char** s1, char* s2) {
    int i = 0;
    while (i < std::strlen(*s1) && (*s1)[i] != '=') i++;

    i ++;
    int j = 0;
    for (; i < std::strlen(*s1) && j < kMaxLineLength; ++i, ++j) {
        s2[j] = (*s1)[i];
    }
    s2[j] = '\0';
}

// parse arguments from terminal
ExitCode ParseArguments(int argc, char** argv, Files& files) {
    if (argc < 3) {
        std::cerr << "not enough arguments: " << argc - 1 << " of 2";
        return ExitCode::kArgumentConsoleError;
    }
    // end strings, because sometimes show strings not empty
    files.template_path[0] = '\0';
    files.data_path[0] = '\0';
    files.output_path[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        argv++;
        if (
            std::strstr(*argv, kArgumentNameTemplateShort)
            || std::strstr(*argv, kArgumentNameTemplateFull)
        ) {
            GetSecondPartOfArgumentLine(argv, files.template_path);
        }
        if (
            std::strstr(*argv, kArgumentNameDataShort)
            || std::strstr(*argv, kArgumentNameDataFull)
        ) {
            GetSecondPartOfArgumentLine(argv, files.data_path);
        }
        if (
            std::strstr(*argv, kArgumentNameOutputShort)
            || std::strstr(*argv, kArgumentNameOutputFull)
        ) {
            GetSecondPartOfArgumentLine(argv, files.output_path);
        }
    }

    if (std::strlen(files.template_path) == 0 
    || std::strlen(files.data_path) == 0) {
        std::cerr << "Not all required arguments: no template or data path";
        return ExitCode::kArgumentConsoleError;
    }
    return ExitCode::kSuccess;
}

// try to open files
ExitCode OpenFiles(Files& files) {
    files.template_file.open(files.template_path);
    if (!files.template_file.is_open()) {
        std::cerr << "Can't open template file: " << files.template_path;
        return ExitCode::kIoError;
    }

    files.data.open(files.data_path);
    if (!files.data.is_open()) {
        std::cerr << "Can't open data file: " << files.data_path;
        return ExitCode::kIoError;
    }

    if (std::strlen(files.output_path) == 0) {
        return ExitCode::kSuccess;
    }
    files.output.open(files.output_path);
    if (!files.output.is_open()) {
        std::cerr << "Can't open output file: " << files.output_path;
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

// big structure of all data in ReadData
struct ProcessingData {
    char buffer[kBufferSize];
    bool comment = false;
    int i = 0;
    SimpleCharVector key;
    KeyValue& key_value;
    char last_buffer_character = '\0';
    int line_number = 1;
    bool looking_for_eq = false; 
    bool reading_key = true;
    bool reading_value = false;
    int scanned = 0;
    SimpleCharVector value;
};

int FindDuplicatingKeys(ProcessingData& d) {
    for (int i = 0; i <= d.key_value.key_num; ++i) {
        if (std::strcmp(d.key_value.keys[i], d.key.line) == 0) {
            return i;
        }
    }
    d.key_value.key_num++;
    return d.key_value.key_num;
}

void SaveKeyValue(ProcessingData& d) {
    int key_index = FindDuplicatingKeys(d);

    EquateCharArrays(d.key.line, d.key.length, d.key_value.keys[key_index]);
    EquateCharArrays(d.value.line, d.value.length, 
        d.key_value.values[key_index]);

    ClearSchVector(d.key);
    ClearSchVector(d.value);
}

ExitCode ProcessDataComments(ProcessingData& d, bool& to_continue) {
    if (d.buffer[d.i] == '\n') {
        d.line_number++;
    }
    if ((d.buffer[d.i] == '#' 
        || d.i < d.scanned - 1 && d.buffer[d.i] == '/' && d.buffer[d.i + 1] == '/'
        || d.i == 0 && d.buffer[d.i] == '/' && d.last_buffer_character == '/')
        ) {
            if (d.key.length && !d.value.length) {
                std::cerr << "Comment started before ended data in " 
                << d.line_number;
                return ExitCode::kOtherError;
            }
            d.comment = true;
            d.reading_key = false;
            
            if (d.reading_value) {
                if (!d.key.length || !d.value.length) {
                    std::cerr << "empty key or value in " << d.line_number;
                    return ExitCode::kOtherError;
                }
                SaveKeyValue(d);
                d.reading_value = false;
            }
    }
    
    if (d.i == 0 && d.last_buffer_character == '/' && d.buffer[d.i] != '/') {
        // comment (last if in function) didn't start, so error
        std::cerr << "syntax error / isn't comment in " << d.line_number;
        return ExitCode::kOtherError;
    }

    if (d.comment) {
        if (d.buffer[d.i] == '\n') {
            d.comment = false;
            d.reading_key = true;
        }
    }
    else if (d.i == d.scanned - 1 && d.buffer[d.i] == '/') {
        // probably start of new comment in the buffer's end
        // situation: ../|/ comment\n
        to_continue = 1;
    }
    return ExitCode::kSuccess;
}

ExitCode ReadDataKey(ProcessingData& d) {
    // spaces or \n before key
    if (
        (d.buffer[d.i] == ' ' || d.buffer[d.i] == '\n') 
        && d.key.length == 0
    ) {
        return ExitCode::kSuccess;
    }
    
    if (d.buffer[d.i] == ' ' || d.buffer[d.i] == '=') {
        // after - key end
        d.reading_key = false;
        d.looking_for_eq = true;
        return ExitCode::kSuccess;
    }

    if (!IsSymbolAllowed(d.buffer[d.i])) {
        if (d.buffer[d.i] == '\n') {
            std::cerr << "Line finished before ended key in " 
            << d.line_number;
            return ExitCode::kOtherError;
        }
        std::cerr << "Incorrect symbol " << d.buffer[d.i] 
        << " in " << d.line_number;
        return ExitCode::kOtherError;
    }
    WriteNewToSchVector(d.key, d.buffer[d.i]);
    
    return ExitCode::kSuccess;
}

ExitCode LookForEquals(ProcessingData& d, bool& to_continue) {
    to_continue = 0;
    if (d.buffer[d.i] == '=') {
        d.looking_for_eq = false;
        d.reading_value = true;

        to_continue = true;
        return ExitCode::kSuccess;
    }
    if (d.buffer[d.i] != ' ') {
        std::cerr << "syntax error in data file: character " 
        << d.buffer[d.i] << " between key and ="  << " in " << d.line_number;

        return ExitCode::kOtherError;
    }
    return ExitCode::kSuccess;
}


ExitCode ReadDataValue(ProcessingData& d) {
    if (d.buffer[d.i] == ' ' && d.value.length == 0) {
        return ExitCode::kSuccess;
    }
    if (d.buffer[d.i] == ' ' && d.value.length || d.buffer[d.i] == '\n'
    || d.i == d.scanned - 1 && d.scanned < kBufferSize) {
        d.reading_value = false;
        if (d.buffer[d.i] == '\n') d.reading_key = true;

        if (d.buffer[d.i] != ' ' && d.buffer[d.i] != '\n') {
            if (!IsSymbolAllowed(d.buffer[d.i])) {
                std::cerr << "Incorrect symbol " << d.buffer[d.i] 
                << " in " << d.line_number;
                return ExitCode::kOtherError;
            }
            WriteNewToSchVector(d.value, d.buffer[d.i]);
        }
        if (!d.value.length) {
            // case \n with empty value
            std::cerr << "Empty value in " << d.line_number - 1;
            return ExitCode::kOtherError;
        }
        SaveKeyValue(d);

        return ExitCode::kSuccess;
    }
    if (!IsSymbolAllowed(d.buffer[d.i])) {
        std::cerr << "Incorrect symbol " << d.buffer[d.i] 
        << " in " << d.line_number;
        return ExitCode::kOtherError;
    }
    WriteNewToSchVector(d.value, d.buffer[d.i]);
    
    return ExitCode::kSuccess;
}

ProcessingData InitializeDataStructure(KeyValue& key_value) {
    return {
        .key_value = key_value,
    };
}

ExitCode ReadData(std::ifstream& file, KeyValue& key_value) {
    ProcessingData data = InitializeDataStructure(key_value);

    while ((data.scanned = file.readsome(data.buffer, kBufferSize))) {
        for (data.i = 0; data.i < data.scanned; ++data.i) {
            bool to_continue = false;
            ExitCode comment_error = ProcessDataComments(data, to_continue);
            if (comment_error != ExitCode::kSuccess) {
                return comment_error;
            }
            if (to_continue) continue;

            if (data.reading_key) {
                ExitCode reading_key_error = ReadDataKey(data);
                if (reading_key_error != ExitCode::kSuccess) {
                    return reading_key_error;
                }
            }
            
            if (data.looking_for_eq) {
                ExitCode looking_for_eq_error = LookForEquals(data, to_continue);
                if (looking_for_eq_error != ExitCode::kSuccess) {
                    return looking_for_eq_error;
                }
                if (to_continue) continue;
            }
            
            if (data.reading_value) {
                ExitCode reading_value_error = ReadDataValue(data);
                if (reading_value_error != ExitCode::kSuccess) {
                    return reading_value_error;
                } 
            }

            if (data.buffer[data.i] == '\n') {
                if (data.key.length || data.value.length) {
                    std::cerr << "Not finished data: key or value not ended and"
                    " new line started in " << data.line_number;
                    return ExitCode::kOtherError;
                }
                data.reading_key = true;
            }
        }
        data.last_buffer_character = data.buffer[data.scanned - 1];
    }
    if (data.key.length || data.value.length) {
        std::cerr << "Not finished data: key or value not ended (saved) in " 
        << data.line_number;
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

// find key from key_value and print it
ExitCode FindKey(std::ofstream& out, char* key, KeyValue& key_value) {
    if (std::strlen(key) == 0) {
        std::cerr << "empty key";
        return ExitCode::kTemplateSyntaxError;
    }

    for (int j = 0; j <= key_value.key_num; ++j) {
        if (std::strcmp(key_value.keys[j], key) == 0) {
            OutputCharacters(out, key_value.values[j]);
            return ExitCode::kSuccess;
        }
    }
    std::cerr << "non existing key " << key << " in template";
    return ExitCode::kNonExistingKeyInTemplate;
}

// structure of all template data in ReadTemplate
struct TemplateData {
    char buffer[kBufferSize];
    bool closing_scopes = false; // signal, we find }, next must be }
    int i = 0;
    SimpleCharVector key;
    KeyValue& key_value;
    int line_number = 1;
    std::ofstream& out;
    bool reading_key = false;
    bool reading_scopes = false;  // includeing key
    int scanned = 0;
    char two_last_buffer_symbols[3] = {'\0', '\0', '\0'};
};

ExitCode CloseScopesTemplate(TemplateData& d, bool& to_continue) {
    to_continue = 0;
    if (d.buffer[d.i] == '}' && d.reading_scopes) {
        if (!d.closing_scopes) {
            d.closing_scopes = true;
            to_continue = 1;
            return ExitCode::kSuccess;
        }
        d.closing_scopes = false;
        d.reading_scopes = false;
        // ready key
    
        // find key and print it
        ExitCode find_key_error = FindKey(d.out, d.key.line, d.key_value);

        if (find_key_error != ExitCode::kSuccess) {
            std::cerr << " in " << d.line_number;
            return find_key_error;
        }

        ClearSchVector(d.key);
        to_continue = 1;
        return ExitCode::kSuccess;
    }
    if (d.closing_scopes) {
        std::cerr << "one closing scope } isn't closing variable }} "
        << "in " << d.line_number;
        return ExitCode::kTemplateSyntaxError;
    }

    // last 2 {{
    if (d.i == d.scanned - 2 && d.buffer[d.i] == '{' && d.buffer[d.i + 1] == '{') {
        to_continue = 1;
        return ExitCode::kSuccess;
    }
    if (d.i == d.scanned - 1 && d.buffer[d.i] == '{') {
        to_continue = 1;
        return ExitCode::kSuccess;
    }
    return ExitCode::kSuccess;
}

ExitCode OpenScopesTemplate(TemplateData& d) {
    // find first {
    // if we catch { it's not buffer's end because we catch it above
    // if we catch { in i + 1 it's not end too
    if (
        d.i == 0 && d.buffer[d.i] == '{' 
        && d.two_last_buffer_symbols[1] == '{' && d.buffer[d.i + 1] != '{'
    ) {
        d.reading_scopes = true;
        d.i += 1; // skip current {
        if (d.two_last_buffer_symbols[0] == '{') {
            OutputCharacters(d.out, d.two_last_buffer_symbols);
        }
        d.two_last_buffer_symbols[0] = '\0';
        d.two_last_buffer_symbols[1] = '\0';
    }
    else if (d.i == 0 && d.buffer[d.i] != '{' 
        && std::strcmp(d.two_last_buffer_symbols, "{{") == 0) {
        if (d.reading_scopes) {
            std::cerr << "try to open {{ in openned scopes, now we are"
            << " reading scopes containing, no more scopes in " 
            << d.line_number;
            return ExitCode::kTemplateSyntaxError;
        }
        d.reading_scopes = true;
        d.two_last_buffer_symbols[0] = '\0';
        d.two_last_buffer_symbols[1] = '\0';
    } else if (d.i == 0 && !d.reading_scopes) {
        if (std::strcmp(d.two_last_buffer_symbols, "{{") == 0) {
        OutputCharacters(d.out, d.two_last_buffer_symbols);
        d.two_last_buffer_symbols[0] = '\0';
        d.two_last_buffer_symbols[1] = '\0';
        }
        else if (d.two_last_buffer_symbols[1] == '{') {
            OutputTemplate(d.out, d.two_last_buffer_symbols[1]);
            d.two_last_buffer_symbols[0] = '\0';
            d.two_last_buffer_symbols[1] = '\0';
        }
    }

    if (d.buffer[d.i] == '{' && d.buffer[d.i + 1] == '{' 
        && d.buffer[d.i + 2] != '{') {
        if (d.reading_scopes) {
            std::cerr << "try to open {{ in openned scopes, now we are "
            << "reading scopes containing, no more scopes in " << d.line_number;
            return ExitCode::kTemplateSyntaxError;
        }
        d.reading_scopes = true;
        d.i += 2; // the next is {{, so skip it to read key
    }
    return ExitCode::kSuccess;
}

ExitCode ReadScopesContaining(TemplateData& d, bool& to_continue) {
    to_continue = 0;
    if (d.reading_scopes) {
        if (d.buffer[d.i] == ' ') {
            if (d.reading_key) {
                d.reading_key = false;
            }
            to_continue = 1;
            return ExitCode::kSuccess;
        }
        // stopped reading but get symbol
        if (!d.reading_key && d.key.length) {
            std::cerr << "key is ended, but get symbol not space "
            << "or closing scope in " << d.line_number;
            return ExitCode::kTemplateSyntaxError;
        }
        d.reading_key = true;
        if (!IsSymbolAllowed(d.buffer[d.i])) {
            std::cerr << "Incorrect symbol " << d.buffer[d.i] 
            << " in template in " << d.line_number;
            return ExitCode::kNonExistingKeyInTemplate;
        }
        WriteNewToSchVector(d.key, d.buffer[d.i]);
    }
    return ExitCode::kSuccess;
}

TemplateData InitializeTemplateDataStructure(
    std::ofstream& out, KeyValue& key_value
) {
    return {
        .key_value = key_value,
        .out = out
    };
}

ExitCode ReadTemplate(
    std::ifstream& file, std::ofstream& out, KeyValue& key_value) {
    TemplateData data = InitializeTemplateDataStructure(
        out, key_value
    );

    while ((data.scanned = file.readsome(data.buffer, kBufferSize))) {
        for (data.i = 0; data.i < data.scanned; ++data.i) {
            if (data.buffer[data.i] == '\n') {
                data.line_number++;
            }
            bool to_continue = 0;
            ExitCode closing_scopes_code = CloseScopesTemplate(data, to_continue);
            if (closing_scopes_code != ExitCode::kSuccess) {
                return closing_scopes_code;
            }
            if (to_continue) continue;

            ExitCode open_scopes_code = OpenScopesTemplate(data);
            if (open_scopes_code != ExitCode::kSuccess) {
                return open_scopes_code;
            }
            
            ExitCode reading_scopes_code = ReadScopesContaining(data, to_continue);
            if (reading_scopes_code != ExitCode::kSuccess) {
                return reading_scopes_code;
            }
            if (to_continue) continue;

            // common symbols
            if (!data.reading_scopes) {
                OutputTemplate(data.out, data.buffer[data.i]);
            }
        }
        data.two_last_buffer_symbols[0] = data.buffer[data.scanned - 2];
        data.two_last_buffer_symbols[1] = data.buffer[data.scanned - 1];
    }
    if (std::strcmp(data.two_last_buffer_symbols, "{{") == 0) {
        std::cerr << "{{ in file's end";
        return ExitCode::kTemplateSyntaxError;
    }
    return ExitCode::kSuccess;
}

void CloseFiles(Files& files) {
    if (files.template_file.is_open()) {
        files.template_file.close();
    }
    if (files.data.is_open()) {
        files.data.close();
    }
    if (files.output.is_open()) {
        files.output.close();
    }
}

int main(int argc, char** argv){
    Files files;
    ExitCode argument_process_code = ParseArguments(
        argc, argv, files
    );
    if (argument_process_code != ExitCode::kSuccess) {
        std::cerr << "\nERROR during reading arguments" << std::endl;
        return static_cast<int>(argument_process_code);
    }

    ExitCode files_open_code = OpenFiles(files);
    if (files_open_code != ExitCode::kSuccess) {
        CloseFiles(files);
        std::cerr << "\nERROR during opening files" << std::endl;
        return static_cast<int>(files_open_code);
    }

    KeyValue key_value;
    ExitCode process_data_code = ReadData(files.data, key_value);
    if (process_data_code != ExitCode::kSuccess) {
        CloseFiles(files);
        std::cerr << " line\nERROR during reading data file" << std::endl;
        return static_cast<int>(process_data_code);
    }

    ExitCode read_template_code = ReadTemplate(
        files.template_file, files.output, key_value);
    if (read_template_code != ExitCode::kSuccess) {
        CloseFiles(files);
        std::cerr << " line\nERROR during reading template file" << std::endl;
        return static_cast<int>(read_template_code);
    }

    CloseFiles(files);
    return static_cast<int>(ExitCode::kSuccess);
}

// #include <iostream>

// void split_out(const char* str, const char* sep) {
//     int sep_length = 0;
//     for (const char* i = sep; i != '\0'; ++i) {
//         sep_length++;
//     }

//     for (; *str != '\0'; ++str) {
//         bool is_sep = true;
//         const char* j = sep;
//         for (const char* i = str; *i != '\0' && *j != '\0'; ++i, ++j) {
//             if (*i != *j) {
//                 is_sep = false;
//                 break;
//             }
//         }
//         if (is_sep && *j == '\0') {
//             std::cout << '\n';
//             str += sep_length - 1;
//         } else {
//             std::cout << *str;
//         }
        
//     }
// }

// int main(int argc, char** argv) {
//     split_out(",A,b,c,d,,,", ",");
// }
