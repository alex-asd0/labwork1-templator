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
const size_t kBufferSize = 5 + 1;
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
const char kAllowedCharacters[] = "abcdefghijklmnopqrstuvwxyzAbCDEFGHIJKLMNO" \
"PQRSTUVWXYZ0123456789_";


// write string to char (in ParseArguments)
void WriteFromStringToChar(char** s1, char* s2) {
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
            WriteFromStringToChar(argv, template_path);
        }
        if (
            std::strstr(*argv, kArgumentNameDataShort)
            || std::strstr(*argv, kArgumentNameDataFull)
        ) {
            WriteFromStringToChar(argv, data_path);
        }
        if (
            std::strstr(*argv, kArgumentNameOutputShort)
            || std::strstr(*argv, kArgumentNameOutputFull)
        ) {
            WriteFromStringToChar(argv, output_path);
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
    std::ifstream& data_file, std::ifstream& output_file,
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

// Parsing data from data file to char massive - 
// key pos = 2 * n, value pos = 2 * n + 1
ExitCode ProcessData(std::ifstream& data_file, int& key_value_number,
    char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    char line[kMaxLineLength];

    for (int i = 0; data_file.getline(line, kMaxLineLength, '\n'); ++i) {
        int j = 0;
        // skip spaces in the begining
        for (;j < std::strlen(line) && line[j] == ' '; ++j) {}

        // skip comments (# or //)
        if (line[j] == '#' || line[j] == '/' && line[j + 1] == '/') {
            continue;
        }
        // read KEY
        for (int k = 0; 
            j < std::strlen(line) && line[j] != '=' && line[j] != ' '; 
            ++j, ++k) {
            if (!IsSymbolAllowed(line[j])) {
                std::cerr << "Incorrect symbol " << line[j] 
                << " in line " << i + 1 << '\n';
                return ExitCode::kOtherError;
            }
            key_value[2 * i][k] = line[j];
        }

        // skip spaces between KEY and =
        for (; j < std::strlen(line) && line[j] == ' '; ++j) {}
        j++;  // skip =
        // skip spaces between = and VALUE
        for (; j < std::strlen(line) && line[j] == ' '; ++j) {}
        
        // read VALUE
        for (int k = 0; j < std::strlen(line) && line[j] != ' '; ++j, ++k) {
            if (!IsSymbolAllowed(line[j])) {
                std::cerr << "Incorrect symbol " << line[j] << " in line " 
                << i + 1 << '\n';
                return ExitCode::kOtherError;
            }
            key_value[2 * i + 1][k] = line[j];
        }

        if (std::strlen(key_value[2 * i]) == 0 
        || std::strlen(key_value[2 * i + 1]) == 0) {
            std::cerr << "There is no key or value in data file in " 
            << i + 1 << " line" << '\n';
            return ExitCode::kOtherError;
        }
        key_value_number++;
    }
    return ExitCode::kSuccess;
}

// find key from key_value massive and print it
ExitCode FindKey(char* key, int key_value_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    if (std::strlen(key) == 0) {
        std::cerr << "empty key\n";
        return ExitCode::kTemplateSyntaxError;
    }

    bool key_found = false;
    for (int j = key_value_num * 2 - 2; j >= 0; j -= 2) {
        if (std::strcmp(key_value[j], key) == 0) {
            std::cout << key_value[j + 1];
            key_found = true;
        }
    }
    if (!key_found) {
        std::cerr << "non existing key " << key << " in template\n";
        return ExitCode::kNonExestingKeyInTemplate;
    }
    return ExitCode::kSuccess;
}

ExitCode ReadKeyTemplate(std::ifstream& file, const int key_value_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {

    bool reading_scopes = false;
    bool reading_key = false;
    bool closing_scopes = false;  // signal, we find }, next must be }
    
    char key[kMaxLineLength];
    int key_ind = 0;
    key[0] = '\0';
    char buffer[kBufferSize];
    char two_last_buffer_symbols[2] = "";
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
                ExitCode find_key_error = FindKey(key, key_value_num, key_value);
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
                    std::cerr << "bad symbol";
                    return ExitCode::kNonExestingKeyInTemplate;
                }
                
                key[key_ind] = buffer[i];
                key_ind++;
                key[key_ind] = '\0';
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

            // we find second {
            // if (buffer[i] == '{' 
            //     && buffer[i + 1] != '{'
            //     && (i > 0 && buffer[i - 1] == '{' 
            //         || two_last_buffer_symbols[1] == '{')
            //     || buffer[i] != '{' && two_last_buffer_symbols == "{{") {

            // find first {
            // if we catch { it's not buffer's end because we catch it above
            // if w catch { in i + 1 it's not end too
            if (i == 0 && buffer[i] != '{' && two_last_buffer_symbols == "{{") {
                if (reading_scopes) {
                    std::cerr << "syntax";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = true;
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
            }
            if (buffer[i] == '{' && buffer[i + 1] == '{' && buffer[i + 2] != '{') {
                if (reading_scopes) {
                    std::cerr << "syntax";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = true;
                i++; // the next is {, so skip it to read key
            }

            if (two_last_buffer_symbols == "{{") {
                std::cout << two_last_buffer_symbols[1];
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
            }
            else if (two_last_buffer_symbols[0] == '{') {
                std::cout << two_last_buffer_symbols[0];
                two_last_buffer_symbols[0] = '\0';
                two_last_buffer_symbols[1] = '\0';
            }
            
            // common symbols
            if (!reading_scopes) {
                std::cout << buffer[i];
            }
        }
        two_last_buffer_symbols[0] = scanned - 2 >= 0 ? buffer[scanned - 2] : '\0';
        two_last_buffer_symbols[1] = buffer[scanned - 1];
    }
    if (two_last_buffer_symbols == "{{") {
        std::cerr << "{{ in file's end";
        return ExitCode::kTemplateSyntaxError;
    }
    return ExitCode::kSuccess;
}
// 
ExitCode ProcessTemplate(std::ifstream& file, const int key_value_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    char line[kBufferSize];
    char scopes_content[kBufferSize];
    char key[kMaxLineLength];
    bool reading_scopes = false;
    while (file.readsome(line, kBufferSize - 1)) {
        line[kBufferSize - 1] = '\0';
        for (int i = 0; i < std::strlen(line); ++i) {
            if (line[i] == '}' && line[i + 1] == '}') {
                if (!reading_scopes) {
                    std::cerr << "2 closing }} without opened {{ in template\n";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = false;

            }
            
            if (line[i] == '{' || reading_scopes) {
                if (line[++i] != '{' || reading_scopes) {
                    std::cout << "{" << line[i];
                    continue;
                }
                /// TODO: при открытии скобок добавлять все содержимое в резервный буфер
                // если скобки закрываются, то обнулять буфер
                // если строка заканчивается, дальше читаем из буфера + новой строки (длина переменной ограничена 100 символами)
                i++;
                for (; i < std::strlen(line) && line[i] == ' '; ++i) {}
                key[0] = '\0';
                
                for (int j = 0; i < std::strlen(line) && line[i] != ' ' && line[i] != '}'; ++i, ++j) {
                    key[j] = line[i];
                    key[j + 1] = '\0';  // last symbol is \0
                }

                ExitCode find_key_code = FindKey(key, key_value_num, key_value);
                if (find_key_code != ExitCode::kSuccess) {
                    return find_key_code;
                }
                
                for (; i < std::strlen(line) && line[i] == ' '; ++i) {}
                
                if (line[i] != '}' || line[++i] != '}') {
                    std::cerr << "no closing scope }\n";
                    return ExitCode::kTemplateSyntaxError;
                }
                reading_scopes = false;
                i++;
            }
            std::cout << line[i];
        }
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

	std::ifstream template_file, data_file, output_file;

    ExitCode files_open_code = OpenFiles(template_file, data_file, output_file,
        template_path, data_path, output_path);
    if (files_open_code != ExitCode::kSuccess) {
        return static_cast<int>(files_open_code);
    }

    char key_value[kMaxKeyValueNumber][kMaxLineLength];
    int key_value_number = 0;
    ExitCode process_data_code = ProcessData(data_file, key_value_number, key_value);
    if (process_data_code != ExitCode::kSuccess) {
        return static_cast<int>(process_data_code);
    }

    ExitCode process_template_code = ReadKeyTemplate(template_file, 
        key_value_number, key_value);
    if (process_template_code != ExitCode::kSuccess) {
        return static_cast<int>(process_template_code);
    }

    template_file.close();
    data_file.close();
    return 0;
}
