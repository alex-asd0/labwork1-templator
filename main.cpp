#include <cstring>
#include <fstream>
#include <iostream>

// errors code
enum class ExitCode {
    kSuccess = 1,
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
    // end strings, because sometimes show strings not empty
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
        std::cerr << "Not all required arguments: no template path or data"
        << " path" << '\n';
        return ExitCode::kArgumentConsoleError;
    }
    return ExitCode::kSuccess;
}


struct Files {
    std::ifstream template_file;
    std::ofstream output;
    std::ifstream data;
};
// try to open files
ExitCode OpenFiles(
    Files& files,
    const char* template_path, const char* data_path, const char* output_path
    ) {
    files.template_file.open(template_path);
    if (!files.template_file.is_open()) {
        std::cerr << "Can't open template file: " << template_path << '\n';
        return ExitCode::kIoError;
    }

    files.data.open(data_path);
    if (!files.data.is_open()) {
        std::cerr << "Can't open data file: " << data_path << '\n';
        return ExitCode::kIoError;
    }

    if (std::strlen(output_path) == 0) {
        return ExitCode::kSuccess;
    }
    files.output.open(output_path);
    if (!files.output.is_open()) {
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

// big structure of all data in ReadData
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
    if (d.buffer[d.i] == '\n') {
        d.line_number++;
    }

    if ((d.buffer[d.i] == '#' 
        || d.i < d.scanned - 1 && d.buffer[d.i] == '/' && d.buffer[d.i + 1] == '/'
        || d.i == 0 && d.buffer[d.i] == '/' && d.last_buffer_character == '/')
        && d.key.length == 0 && d.value.length == 0 && !d.looking_for_eq) {
            d.comment = true;
            d.reading_key = false;
    }
    
    if (d.i == 0 && d.last_buffer_character == '/' && d.buffer[d.i] != '/') {
        // comment (last if in function) didn't start, so error
        std::cerr << "syntax error in " << d.line_number 
        << " line: / isn't comment" << std::endl;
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
        std::cerr << "Incorrect symbol " << d.buffer[d.i] 
        << " in " << d.line_number << " line" << '\n';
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
        << d.buffer[d.i] << " between key and =" 
        << " in " << d.line_number << " line" << '\n';

        return ExitCode::kOtherError;
    }
    return ExitCode::kSuccess;
}

int FindDuplicatingKeys(ProcessingData& d) {
    for (int i = 0; i <= d.key_number; ++i) {
        if (std::strcmp(d.key_value[i * 2], d.key.line) == 0) {
            return i;
        }
    }
    d.key_number++;
    return d.key_number;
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
                << " in line " << d.line_number << '\n';
                return ExitCode::kOtherError;
            }
            WriteNewToSchVector(d.value, d.buffer[d.i]);
        }

        int key_index = FindDuplicatingKeys(d);

        EquateCharArrays(d.key.line, d.key.length, 
            d.key_value[key_index * 2]);
        EquateCharArrays(d.value.line, d.value.length, 
            d.key_value[key_index * 2 + 1]);

        ClearSchVector(d.key);
        ClearSchVector(d.value);

        return ExitCode::kSuccess;
    }
    if (!IsSymbolAllowed(d.buffer[d.i])) {
        std::cerr << "Incorrect symbol " << d.buffer[d.i] 
        << " in " << d.line_number << " line" << std::endl;
        return ExitCode::kOtherError;
    }
    WriteNewToSchVector(d.value, d.buffer[d.i]);
    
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
    return ExitCode::kNonExistingKeyInTemplate;
}

// structure of all template data in ReadTemplate
struct TemplateData {
    char buffer[kBufferSize];
    bool closing_scopes = false; // signal, we find }, next must be }
    int i = 0;
    SimpleCharVector key;
    const int key_number;
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength];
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
        ExitCode find_key_error = FindKey(d.out, d.key.line,
            d.key_number, d.key_value);

        if (find_key_error != ExitCode::kSuccess) {
            return find_key_error;
        }

        ClearSchVector(d.key);
        to_continue = 1;
        return ExitCode::kSuccess;
    }
    if (d.closing_scopes) {
        std::cerr << "} isn't closing variable";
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
    /* scopes variants
        {{_
        _{{_
    */
    // find first {
    // if we catch { it's not buffer's end because we catch it above
    // if w catch { in i + 1 it's not end too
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
            std::cerr << "syntax";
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
            std::cerr << "syntax";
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
            std::cerr << "syntax";
            return ExitCode::kTemplateSyntaxError;
        }
        d.reading_key = true;
        if (!IsSymbolAllowed(d.buffer[d.i])) {
            std::cerr << "Incorrect symbol " << d.buffer[d.i] 
            << " in template" << "\n";
            return ExitCode::kNonExistingKeyInTemplate;
        }
        WriteNewToSchVector(d.key, d.buffer[d.i]);
    }
    return ExitCode::kSuccess;
}

TemplateData InitializeTemplateDataStructure(
    std::ofstream& out, const int key_number, 
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]
) {
    return {
        .key_number = key_number,
        .key_value = key_value,
        .out = out
    };
}

ExitCode ReadTemplate(
    std::ifstream& file, std::ofstream& out, const int key_number,
    const char (&key_value)[kMaxKeyValueNumber][kMaxLineLength]) {
    TemplateData data = InitializeTemplateDataStructure(
        out, key_number, key_value
    );

    while (data.scanned = file.readsome(data.buffer, kBufferSize)) {
        for (data.i = 0; data.i < data.scanned; ++data.i) {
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
    char template_path[kMaxFilePathLength];
    char data_path[kMaxFilePathLength];
    char output_path[kMaxFilePathLength];

    ExitCode argument_process_code = ParseArguments(
        argc, argv, template_path, data_path, output_path
    );
    if (argument_process_code != ExitCode::kSuccess) {
        return static_cast<int>(argument_process_code);
    }

    Files files;
    ExitCode files_open_code = OpenFiles(
        files,
        template_path, data_path, output_path
    );
    if (files_open_code != ExitCode::kSuccess) {
        CloseFiles(files);
        return static_cast<int>(files_open_code);
    }

    char key_value[kMaxKeyValueNumber][kMaxLineLength];
    int key_number = 0;
    ExitCode process_data_code = ReadData(files.data, key_value, key_number);
    if (process_data_code != ExitCode::kSuccess) {
        std::cerr << "ERROR during reading data file\n";
        CloseFiles(files);
        return static_cast<int>(process_data_code);
    }

    ExitCode process_template_code = ReadTemplate(
        files.template_file, files.output, 
        key_number, key_value);
    if (process_template_code != ExitCode::kSuccess) {
        CloseFiles(files);
        return static_cast<int>(process_template_code);
    }

    CloseFiles(files);
    return 0;
}
