#include <cstring>
#include <fstream>
#include <iostream>

// errors code
enum class ExitCodes {
    success = 1,
    non_exesting_key_in_template,
    argument_console_error,
    io_error,
    template_syntax_error,
    other_error
};

// sizes of smth
const size_t kBufferSize = 512 + 1;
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
ExitCodes ParseArguments(int argc, char** argv,
     char* template_path, char* data_path, char* output_path) {
    if (argc < 3) {
        std::cerr << "not enough arguments" << '\n';
        return ExitCodes::argument_console_error;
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
        return ExitCodes::argument_console_error;
    }
    return ExitCodes::success;
}

// try to open files
ExitCodes OpenFiles(std::ifstream& template_file, 
    std::ifstream& data_file, std::ifstream& output_file,
    char* template_path, char* data_path, char* output_path) {
    template_file.open(template_path);
    if (!template_file.is_open()) {
        std::cerr << "Can't open template file: " << template_path << '\n';
        return ExitCodes::io_error;
    }

    data_file.open(data_path);
    if (!data_file.is_open()) {
        std::cerr << "Can't open data file: " << data_path << '\n';
        return ExitCodes::io_error;
    }

    if (std::strlen(output_path) == 0) {
        return ExitCodes::success;
    }
    output_file.open(output_path);
    if (!output_file.is_open()) {
        std::cerr << "Can't open output file: " << output_path << '\n';
        return ExitCodes::io_error;
    }
    return ExitCodes::success;
}

// check if symbol is allowed
bool CheckSymbol(char symbol) {
    for (int i = 0; i < std::strlen(kAllowedCharacters); ++i) {
        if (symbol == kAllowedCharacters[i]) {
            return true;
        }
    }
    return false;
}

// !!! Поиск реализовать с конца, чтобы принимались последние версии переменных
ExitCodes ProcessData(std::ifstream& data_file, int& key_value_number,
    char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    char line[kMaxLineLength];
    // char key_value[kMaxKeyValueNumber][kMaxLineLength];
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
            if (!CheckSymbol(line[j])) {
                std::cerr << "Incorrect symbol " << line[j] 
                << " in line " << i + 1 << '\n';
                return ExitCodes::other_error;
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
            if (!CheckSymbol(line[j])) {
                std::cerr << "Incorrect symbol " << line[j] << " in line " 
                << i + 1 << '\n';
                return ExitCodes::other_error;
            }
            key_value[2 * i + 1][k] = line[j];
        }

        if (std::strlen(key_value[2 * i]) == 0 
        || std::strlen(key_value[2 * i + 1]) == 0) {
            std::cerr << "There is no key or value in data file in " 
            << i + 1 << " line" << '\n';
            return ExitCodes::other_error;
        }
        key_value_number++;
    }
    return ExitCodes::success;
}

// 
ExitCodes ProcessTemplate(std::ifstream& file, const int key_value_num,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    char line[kBufferSize];
    while (file.readsome(line, kMaxLineLength)) {
        for (int i = 0; i < std::strlen(line); ++i) {
            if (line[i] == '{') {
                if (line[++i] != '{') {
                    std::cout << "{" << line[i];
                    continue;
                }
                i++;
                for (; i < std::strlen(line) && line[i] == ' '; ++i) {}

                char key[kMaxLineLength];
                key[0] = '\0';
                int j = 0;
                for (; i < std::strlen(line) && line[i] != ' ' && line[i] != '}'; ++i, ++j) {
                    key[j] = line[i];
                }
                key[j] = '\0';

                for (int j = key_value_num * 2 - 2; j >= 0; j -= 2) {
                    if (std::strcmp(key_value[j], key) == 0) {
                        std::cout << key_value[j + 1];
                    }
                }
                
                for (; i < std::strlen(line) && line[i] == ' '; ++i) {}
                
                if (line[i] != '}' || line[++i] != '}') {
                    std::cerr << "no closing scope }\n";
                    return ExitCodes::template_syntax_error;
                }
                i++;
            }
            std::cout << line[i];
        }
    }
    std::cout << std::endl;
    return ExitCodes::success;
}

int main(int argc, char** argv){
    char template_path[kMaxFilePathLength];
    char data_path[kMaxFilePathLength];
    char output_path[kMaxFilePathLength];

    ExitCodes argument_process_code = ParseArguments(argc, argv, template_path,
        data_path, output_path);
    if (argument_process_code != ExitCodes::success) {
        return static_cast<int>(argument_process_code);
    }

	std::ifstream template_file, data_file, output_file;

    ExitCodes files_open_code = OpenFiles(template_file, data_file, output_file,
        template_path, data_path, output_path);
    if (files_open_code != ExitCodes::success) {
        return static_cast<int>(files_open_code);
    }

    char key_value[kMaxKeyValueNumber][kMaxLineLength];
    int key_value_number = 0;
    ExitCodes process_data_code = ProcessData(data_file, key_value_number, key_value);
    if (process_data_code != ExitCodes::success) {
        return static_cast<int>(process_data_code);
    }

    ExitCodes process_template_code = ProcessTemplate(template_file, 
        key_value_number, key_value);
    if (process_template_code != ExitCodes::success) {
        return static_cast<int>(process_template_code);
    }

    template_file.close();
    data_file.close();
    return 0;
}
