#include "interpreter.h"
#include <iostream>
#include <fstream>
#include <unordered_set>
#include <unordered_map>
#include <algorithm>

static std::vector<string> declared_classes;
static std::vector<string> imported_namespaces;
static std::unordered_map<string, string> variable_types;

string clean_type(string type);
string clean_expression_string(string expr);

// libraries of origin++.  libraries origib
void import_data(ofstream &file) {
    file << "#include <iostream>" << endl;
    file << "#include <fstream>" << endl;
    file << "#include <vector>" << endl;
    file << "#include <string>" << endl;
    file << "#include <tuple>" << endl;
    file << "#include <variant>" << endl;
    file << "#include \"libraries/originb.h\"" << endl;
    file << "#include \"libraries/riadok.h\"" << endl;
    file << "using namespace std;" << endl;
    file << "static myArray<string> arg;" << endl;
}



//func of intepritator
int verific_var(vector<string> &var, string x) {
    for(const string &l : var) {
        if (l == x) {
            return 1;
        }
    }

    return 0;
}

static bool is_in_string_literal(const string& str, size_t pos) {
    char quote = 0; // лапка, яка відкрила поточний рядок, або 0 поза рядком
    for (size_t i = 0; i < pos && i < str.size(); ++i) {
        if (quote != 0) {
            if (str[i] == '\\') i++; // екранований символ не закриває рядок
            else if (str[i] == quote) quote = 0;
        } else if (str[i] == '"' || str[i] == '\'') {
            quote = str[i];
        }
    }
    return quote != 0;
}

string clean_expression_string(string expr) {
    if (expr == "nic") return "nullptr";
    if (expr.rfind("nas.", 0) == 0) {
        return "this->" + clean_expression_string(expr.substr(4));
    }
    if (expr == "nas") {
        return "this";
    }

    // Replace "is(A, B)" with "(std::dynamic_pointer_cast<B>(A) != nullptr)"
    size_t is_pos = 0;
    while ((is_pos = expr.find("is", is_pos)) != string::npos) {
        bool before_ok = (is_pos == 0 || (!isalnum(static_cast<unsigned char>(expr[is_pos - 1])) && expr[is_pos - 1] != '_'));
        if (is_in_string_literal(expr, is_pos)) before_ok = false;
        size_t next_char = is_pos + 2;
        while (next_char < expr.length() && isspace(static_cast<unsigned char>(expr[next_char]))) {
            next_char++;
        }
        bool after_ok = (next_char < expr.length() && expr[next_char] == '(');
        if (before_ok && after_ok) {
            int depth = 1;
            size_t start_arg = next_char + 1;
            size_t end_pos = start_arg;
            while (end_pos < expr.length() && depth > 0) {
                if (expr[end_pos] == '(') depth++;
                else if (expr[end_pos] == ')') depth--;
                end_pos++;
            }
            if (depth == 0) {
                string inner = expr.substr(start_arg, end_pos - 1 - start_arg);
                size_t comma = inner.find(',');
                if (comma != string::npos) {
                    string arg1 = inner.substr(0, comma);
                    string arg2 = inner.substr(comma + 1);
                    auto trim = [](string s) {
                        size_t first = s.find_first_not_of(" \t\r\n");
                        if (first == string::npos) return string("");
                        size_t last = s.find_last_not_of(" \t\r\n");
                        return s.substr(first, (last - first + 1));
                    };
                    arg1 = trim(arg1);
                    arg2 = trim(arg2);
                    string arg_t = clean_type(arg2);
                    if (arg_t.rfind("std::shared_ptr<", 0) == 0 && arg_t.back() == '>') {
                        arg_t = arg_t.substr(16, arg_t.length() - 17);
                    }
                    string replacement = "(std::dynamic_pointer_cast<" + arg_t + ">(" + arg1 + ") != nullptr)";
                    expr.replace(is_pos, end_pos - is_pos, replacement);
                    is_pos += replacement.length();
                } else {
                    is_pos += 2;
                }
            } else {
                is_pos += 2;
            }
        } else {
            is_pos += 2;
        }
    }

    // Replace "cast(A, B)" with "std::dynamic_pointer_cast<B>(A)"
    size_t cast_pos = 0;
    while ((cast_pos = expr.find("cast", cast_pos)) != string::npos) {
        bool before_ok = (cast_pos == 0 || (!isalnum(static_cast<unsigned char>(expr[cast_pos - 1])) && expr[cast_pos - 1] != '_'));
        if (is_in_string_literal(expr, cast_pos)) before_ok = false;
        size_t next_char = cast_pos + 4;
        while (next_char < expr.length() && isspace(static_cast<unsigned char>(expr[next_char]))) {
            next_char++;
        }
        bool after_ok = (next_char < expr.length() && expr[next_char] == '(');
        if (before_ok && after_ok) {
            int depth = 1;
            size_t start_arg = next_char + 1;
            size_t end_pos = start_arg;
            while (end_pos < expr.length() && depth > 0) {
                if (expr[end_pos] == '(') depth++;
                else if (expr[end_pos] == ')') depth--;
                end_pos++;
            }
            if (depth == 0) {
                string inner = expr.substr(start_arg, end_pos - 1 - start_arg);
                size_t comma = inner.find(',');
                if (comma != string::npos) {
                    string arg1 = inner.substr(0, comma);
                    string arg2 = inner.substr(comma + 1);
                    auto trim = [](string s) {
                        size_t first = s.find_first_not_of(" \t\r\n");
                        if (first == string::npos) return string("");
                        size_t last = s.find_last_not_of(" \t\r\n");
                        return s.substr(first, (last - first + 1));
                    };
                    arg1 = trim(arg1);
                    arg2 = trim(arg2);
                    string arg_t2 = clean_type(arg2);
                    if (arg_t2.rfind("std::shared_ptr<", 0) == 0 && arg_t2.back() == '>') {
                        arg_t2 = arg_t2.substr(16, arg_t2.length() - 17);
                    }
                    string replacement = "std::dynamic_pointer_cast<" + arg_t2 + ">(" + arg1 + ")";
                    expr.replace(cast_pos, end_pos - cast_pos, replacement);
                    cast_pos += replacement.length();
                } else {
                    cast_pos += 4;
                }
            } else {
                cast_pos += 4;
            }
        } else {
            cast_pos += 4;
        }
    }
    
    // Replace "nas." with "this->" or "nas" with "this" checking for word boundaries
    size_t nas_pos = 0;
    while ((nas_pos = expr.find("nas", nas_pos)) != string::npos) {
        bool before_ok = (nas_pos == 0 || (!isalnum(static_cast<unsigned char>(expr[nas_pos - 1])) && expr[nas_pos - 1] != '_'));
        if (is_in_string_literal(expr, nas_pos)) before_ok = false;
        bool after_ok = (nas_pos + 3 == expr.length() || (!isalnum(static_cast<unsigned char>(expr[nas_pos + 3])) && expr[nas_pos + 3] != '_'));
        if (before_ok && after_ok) {
            if (nas_pos + 3 < expr.length() && expr[nas_pos + 3] == '.') {
                expr.replace(nas_pos, 4, "this->");
                nas_pos += 6; // skip "this->"
            } else {
                expr.replace(nas_pos, 3, "this");
                nas_pos += 4; // skip "this"
            }
        } else {
            nas_pos += 3; // skip "nas"
        }
    }

    // Replace "nic" with "nullptr" checking for word boundaries
    size_t nic_pos = 0;
    while ((nic_pos = expr.find("nic", nic_pos)) != string::npos) {
        bool before_ok = (nic_pos == 0 || (!isalnum(static_cast<unsigned char>(expr[nic_pos - 1])) && expr[nic_pos - 1] != '_'));
        if (is_in_string_literal(expr, nic_pos)) before_ok = false;
        bool after_ok = (nic_pos + 3 == expr.length() || (!isalnum(static_cast<unsigned char>(expr[nic_pos + 3])) && expr[nic_pos + 3] != '_'));
        if (before_ok && after_ok) {
            expr.replace(nic_pos, 3, "nullptr");
            nic_pos += 7; // skip "nullptr"
        } else {
            nic_pos += 3; // skip "nic"
        }
    }
    
    size_t dot_pos = 0;
    while ((dot_pos = expr.find('.', dot_pos)) != string::npos) {
        if (is_in_string_literal(expr, dot_pos)) {
            dot_pos += 1;
            continue;
        }
        int start_pos = (int)dot_pos - 1;
        while (start_pos >= 0 && isspace(static_cast<unsigned char>(expr[start_pos]))) {
            start_pos--;
        }
        while (start_pos >= 0) {
            char c = expr[start_pos];
            if (isspace(static_cast<unsigned char>(c))) {
                start_pos--;
                continue;
            }
            if (c == ']') {
                int depth = 1;
                start_pos--;
                while (start_pos >= 0 && depth > 0) {
                    if (expr[start_pos] == ']') depth++;
                    else if (expr[start_pos] == '[') depth--;
                    start_pos--;
                }
            } else if (c == ')') {
                int depth = 1;
                start_pos--;
                while (start_pos >= 0 && depth > 0) {
                    if (expr[start_pos] == ')') depth++;
                    else if (expr[start_pos] == '(') depth--;
                    start_pos--;
                }
            } else if (isalnum(static_cast<unsigned char>(c)) || c == '_') {
                start_pos--;
            } else {
                break;
            }
        }
        start_pos++;
        
        string prefix = expr.substr(start_pos, dot_pos - start_pos);
        string base_name = prefix;
        size_t bracket_pos = prefix.find('[');
        if (bracket_pos != string::npos) {
            base_name = prefix.substr(0, bracket_pos);
        }
        
        size_t first_alpha = base_name.find_first_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_");
        if (first_alpha != string::npos) {
            base_name = base_name.substr(first_alpha);
        } else {
            base_name = "";
        }
        while (!base_name.empty() && !isalnum(static_cast<unsigned char>(base_name.back())) && base_name.back() != '_') {
            base_name.pop_back();
        }
        
        string clean_pref = prefix;
        size_t pref_first = clean_pref.find_first_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_");
        if (pref_first != string::npos) {
            clean_pref = clean_pref.substr(pref_first);
        }
        while (!clean_pref.empty() && isspace(static_cast<unsigned char>(clean_pref.back()))) {
            clean_pref.pop_back();
        }
        
        bool is_class = false;
        if (variable_types.count(base_name)) {
            string var_type = variable_types[base_name];
            bool has_brackets = (prefix.find('[') != string::npos);
            if (has_brackets && var_type.rfind("list<", 0) == 0 && var_type.back() == '>') {
                var_type = var_type.substr(5, var_type.length() - 6);
            }
            if (var_type.rfind("std::shared_ptr<", 0) == 0 && var_type.back() == '>') {
                var_type = var_type.substr(16, var_type.length() - 17);
            }
            if (std::find(declared_classes.begin(), declared_classes.end(), var_type) != declared_classes.end()) {
                is_class = true;
            }
        }
        bool is_string_method = (expr.substr(dot_pos + 1, 4) == "size" ||
                                 expr.substr(dot_pos + 1, 6) == "substr" ||
                                 expr.substr(dot_pos + 1, 4) == "find" ||
                                 expr.substr(dot_pos + 1, 5) == "empty" ||
                                 expr.substr(dot_pos + 1, 5) == "clear" ||
                                 expr.substr(dot_pos + 1, 6) == "append" ||
                                 expr.substr(dot_pos + 1, 5) == "erase");
        if (!is_class && prefix.find('[') != string::npos && !is_string_method) {
            is_class = true;
        }
        bool is_namespace = (std::find(imported_namespaces.begin(), imported_namespaces.end(), base_name) != imported_namespaces.end());
        if (clean_pref.rfind("nas", 0) == 0 || is_class) {
            expr.replace(dot_pos, 1, "->");
            dot_pos += 2; // skip "->"
        } else if (is_namespace) {
            expr.replace(dot_pos, 1, "::");
            dot_pos += 2; // skip "::"
        } else {
            dot_pos += 1; // skip "."
        }
    }

    // Convert ClassName(...) or ns::ClassName(...) to std::make_shared<ClassName>(...) for any declared class
    for (const auto& cls : declared_classes) {
        if (cls.empty() || cls.find("::") != string::npos || cls.find('.') != string::npos) continue;
        size_t c_pos = 0;
        while ((c_pos = expr.find(cls, c_pos)) != string::npos) {
            size_t full_start = c_pos;
            string full_cls_name = cls;
            if (c_pos >= 2 && expr.substr(c_pos - 2, 2) == "::") {
                int ns_p = (int)c_pos - 3;
                while (ns_p >= 0 && (isalnum(static_cast<unsigned char>(expr[ns_p])) || expr[ns_p] == '_')) {
                    ns_p--;
                }
                ns_p++;
                string ns_name = expr.substr(ns_p, c_pos - 2 - ns_p);
                if (std::find(imported_namespaces.begin(), imported_namespaces.end(), ns_name) != imported_namespaces.end()) {
                    full_start = ns_p;
                    full_cls_name = ns_name + "::" + cls;
                }
            }
            
            bool before_ok = (full_start == 0 || (!isalnum(static_cast<unsigned char>(expr[full_start - 1])) && expr[full_start - 1] != '_' && expr[full_start - 1] != '>'));
            if (is_in_string_literal(expr, full_start)) before_ok = false;
            if (full_start >= 12 && expr.substr(full_start - 12, 12) == "make_shared<") before_ok = false;
            if (full_start >= 6 && expr.substr(full_start - 6, 6) == "class ") before_ok = false;
            if (full_start >= 1 && expr[full_start - 1] == '~') before_ok = false;
            
            size_t after_pos = c_pos + cls.size();
            while (after_pos < expr.size() && isspace(static_cast<unsigned char>(expr[after_pos]))) after_pos++;
            bool after_ok = (after_pos < expr.size() && expr[after_pos] == '(');
            
            if (before_ok && after_ok) {
                string replacement = "std::make_shared<" + full_cls_name + ">";
                expr.replace(full_start, (c_pos + cls.size()) - full_start, replacement);
                c_pos = full_start + replacement.size();
            } else {
                c_pos += cls.size();
            }
        }
    }

    return expr;
}

string clean_token(string token) {
    // De-mangle reserved-keyword type names that were prefixed with '_' by the lexer.
    // These appear in expressions as type-cast calls, e.g. _double(count) → double(count).
    // Special case: _string(x) → ori_str(x) to avoid conflict with std::string type name.
    static const std::vector<std::pair<std::string,std::string>> type_demangle = {
        {"_int", "int"}, {"_double", "double"}, {"_float", "float"},
        {"_char", "char"}, {"_bool", "bool"}, {"_void", "void"},
        {"_string", "ori_str"}, {"_list", "list"}, {"_dict", "dict"},
        {"_auto", "auto"}
    };
    for (const auto& p : type_demangle) {
        // Only replace if it's the whole token or a prefix before '('
        if (token == p.first || token.rfind(p.first + "(", 0) == 0) {
            token.replace(0, p.first.size(), p.second);
            break;
        }
    }
    return clean_expression_string(token);
}

string clean_tokens_list(const vector<string>& tokens) {
    string joined = "";
    for (size_t i = 0; i < tokens.size(); ++i) {
        joined += tokens[i];
        if (i + 1 < tokens.size() && tokens[i] != "[" && tokens[i+1] != "]" && tokens[i] != "(" && tokens[i+1] != ")") {
            joined += " ";
        }
    }
    return clean_expression_string(joined);
}

string clean_type(string type) {
    if (type == "File" || type == "File&") return "File&";
    if (type.rfind("std::shared_ptr<", 0) == 0 && type.back() == '>') return type;
    
    // Trim whitespace
    size_t first = type.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    size_t last = type.find_last_not_of(" \t\r\n");
    type = type.substr(first, (last - first + 1));

    // Handle pointers: int*, Task*, etc.
    if (!type.empty() && type.back() == '*') {
        string base = type.substr(0, type.size() - 1);
        string c_base = clean_type(base);
        if (c_base.rfind("std::shared_ptr<", 0) == 0 && c_base.back() == '>') {
            c_base = c_base.substr(16, c_base.length() - 17);
        }
        return c_base + "*";
    }

    // Handle array brackets suffix: int[], int[][], Task[], Task[][]
    if (type.size() >= 2 && type.substr(type.size() - 2) == "[]") {
        string base = type.substr(0, type.size() - 2);
        return "list<" + clean_type(base) + ">";
    }

    // Namespaces
    for (const auto& ns : imported_namespaces) {
        if (type.rfind(ns + ".", 0) == 0) {
            type.replace(0, ns.size() + 1, ns + "::");
            break;
        }
    }

    // Declared classes -> std::shared_ptr<Class>
    if (std::find(declared_classes.begin(), declared_classes.end(), type) != declared_classes.end()) {
        return "std::shared_ptr<" + type + ">";
    }

    // Convert outer [ ... ] to < ... > for list[...] and dict[...]
    size_t bracket_open = type.find('[');
    if (bracket_open != string::npos) {
        size_t bracket_close = type.rfind(']');
        if (bracket_close != string::npos && bracket_close > bracket_open) {
            string base = type.substr(0, bracket_open);
            string inner = type.substr(bracket_open + 1, bracket_close - bracket_open - 1);
            if (base.empty()) {
                return "list<" + clean_type(inner) + ">";
            }
            return clean_type(base) + "<" + clean_type(inner) + ">";
        }
    }

    // Handle template types like list<T> or dict<K, V>
    size_t open_bracket = type.find('<');
    if (open_bracket != string::npos) {
        size_t close_bracket = type.rfind('>');
        if (close_bracket != string::npos && close_bracket > open_bracket) {
            string base = type.substr(0, open_bracket);
            string inner = type.substr(open_bracket + 1, close_bracket - open_bracket - 1);
            int d = 0;
            vector<string> parts;
            string cur = "";
            for (char c : inner) {
                if (c == '<' || c == '(' || c == '[') d++;
                else if (c == '>' || c == ')' || c == ']') d--;
                else if (c == ',' && d == 0) {
                    parts.push_back(cur);
                    cur = "";
                    continue;
                }
                cur += c;
            }
            if (!cur.empty()) parts.push_back(cur);
            
            string cleaned_inner = "";
            for (size_t i = 0; i < parts.size(); ++i) {
                cleaned_inner += clean_type(parts[i]);
                if (i + 1 < parts.size()) cleaned_inner += ", ";
            }
            return clean_type(base) + "<" + cleaned_inner + ">";
        }
    }

    // If type contains colon: K:V -> dict<K, V>
    size_t colon_pos = type.find(':');
    if (colon_pos != string::npos) {
        string key_part = type.substr(0, colon_pos);
        string val_part = type.substr(colon_pos + 1);
        return "dict<" + clean_type(key_part) + ", " + clean_type(val_part) + ">";
    }

    static const vector<pair<string, string>> replacements = {
        {"_int", "int"},
        {"_double", "double"},
        {"_string", "string"},
        {"_bool", "bool"},
        {"_float", "float"},
        {"_char", "char"},
        {"_void", "void"},
        {"_list", "list"},
        {"_dict", "dict"}
    };
    for (const auto& r : replacements) {
        size_t pos = 0;
        while ((pos = type.find(r.first, pos)) != string::npos) {
            type.replace(pos, r.first.length(), r.second);
            pos += r.second.length();
        }
    }
    
    return type;
}

bool has_return_node(const shared_ptr<AST>& node) {
    if (!node) return false;
    if (dynamic_pointer_cast<Return_node>(node)) return true;
    
    if (auto j = dynamic_pointer_cast<Jak>(node)) {
        for (const auto& child : j->true_branch) {
            if (has_return_node(child)) return true;
        }
        for (const auto& child : j->false_branch) {
            if (has_return_node(child)) return true;
        }
    }
    if (auto c = dynamic_pointer_cast<Cykl>(node)) {
        for (const auto& child : c->body) {
            if (has_return_node(child)) return true;
        }
    }
    if (auto t = dynamic_pointer_cast<Takt>(node)) {
        for (const auto& child : t->body) {
            if (has_return_node(child)) return true;
        }
    }
    return false;
}

string type_of_fun(const vector<vector<string>>& control_return, const vector<shared_ptr<AST>>& body) {
    if (control_return.empty()) {
        for (const auto& node : body) {
            if (has_return_node(node)) {
                return "auto";
            }
        }
        return "void";
    }
    
    vector<string> alt;
    for(const auto &kod : control_return) {
        if (kod.size() > 1) {
            string tuple_type = "std::tuple<";
            for(size_t i = 0; i < kod.size(); i++) {
                tuple_type += clean_type(kod[i]);
                if (i + 1 < kod.size()) tuple_type += ", ";
            }
            tuple_type += ">";
            alt.push_back(tuple_type);
        }
        else {
            // поодинокий тип
            alt.push_back(clean_type(kod[0]));
        }
    }

    if (alt.size() == 1) {
        return alt[0]; 
    }

    string variant_type = "Variant<";
    for (size_t i = 0; i < alt.size(); ++i) {
        variant_type += alt[i];
        if (i + 1 < alt.size()) variant_type += ", ";
    }
    variant_type += ">";


    return variant_type;
}


//print func (оголошення функцій)
void print_baza(const vector<shared_ptr<AST>>& tree, ofstream &file) {
    for (const auto& node : tree) {
        if (auto f = dynamic_pointer_cast<Func_create>(node)) {
            vector<string> clean_args;
            for (const auto& arg : f->arg_func) {
                if (arg != " " && arg != "," && !arg.empty()) {
                    clean_args.push_back(arg);
                }
            }
            // Build template params only for untyped args
            vector<size_t> template_idxs;
            for (size_t k = 0; k < clean_args.size(); ++k) {
                bool has_type = (k < f->arg_types.size() && !f->arg_types[k].empty());
                if (!has_type) template_idxs.push_back(k);
            }
            if (!template_idxs.empty()) {
                file << "template <";
                for (size_t j = 0; j < template_idxs.size(); ++j) {
                    file << "typename T" << template_idxs[j];
                    if (j + 1 < template_idxs.size()) file << ", ";
                }
                file << "> ";
            }
            file << type_of_fun(f->control_return, f->body) << " " << f->name << "(";
            for (size_t k = 0; k < clean_args.size(); ++k) {
                bool has_type = (k < f->arg_types.size() && !f->arg_types[k].empty());
                if (has_type) {
                    file << clean_type(f->arg_types[k]) << " " << clean_args[k];
                } else {
                    file << "T" << k << " " << clean_args[k];
                }
                if (k + 1 < clean_args.size()) file << ", ";
            }
            file << ");" << endl;
        }
        else if (auto imp = dynamic_pointer_cast<Import>(node)) {
            file << "namespace " << imp->import_name << " {" << endl;
            print_baza(imp->import_body, file);
            file << "}" << endl;
        }
    }

    
}

void Interpreter::print_tree(const shared_ptr<AST>& node, int depth, ofstream &file, vector<string> &var_or) {
    if (!node) return;

    string indent(depth * 2, ' ');

    if (auto p = dynamic_pointer_cast<Print>(node)) {
        file << indent << "cout << ";
        vector<string> current_group;
        for (size_t i = 0; i < p->str.size(); ++i) {
            const auto& s = p->str[i];
            if (s == ",") {
                file << clean_tokens_list(current_group) << " << ' ' << ";
                current_group.clear();
            } else {
                current_group.push_back(s);
            }
        }
        if (!current_group.empty()) {
            file << clean_tokens_list(current_group);
        }
        file << " << endl;" << endl;
    }
    

    else if (auto f = dynamic_pointer_cast<Func_create>(node)) {

        /*
        for (int i = 0; i < f->control_return.size(); i++) {
            for (int y = 0; y < f->control_return[i].size(); y++) {
                cout << f->control_return[i][y] << endl;
            }
        }
        */


        auto types = type_of_fun(f->control_return, f->body);
        //cout << types << endl;
    
        vector<string> clean_args;
        for (const auto& arg : f->arg_func) {
            if (arg != " " && arg != "," && !arg.empty()) {
                clean_args.push_back(arg);
            }
        }
        file << indent;
        // Build template params only for untyped args
        vector<size_t> template_idxs;
        for (size_t k = 0; k < clean_args.size(); ++k) {
            bool has_type = (k < f->arg_types.size() && !f->arg_types[k].empty());
            if (!has_type) template_idxs.push_back(k);
        }
        if (!template_idxs.empty()) {
            file << "template <";
            for (size_t j = 0; j < template_idxs.size(); ++j) {
                file << "typename T" << template_idxs[j];
                if (j + 1 < template_idxs.size()) file << ", ";
            }
            file << "> ";
        }
        file << types <<" "<< f->name << "(";
        for (size_t k = 0; k < clean_args.size(); ++k) {
            bool has_type = (k < f->arg_types.size() && !f->arg_types[k].empty());
            if (has_type) {
                file << clean_type(f->arg_types[k]) << " " << clean_args[k];
            } else {
                file << "T" << k << " " << clean_args[k];
            }
            if (k + 1 < clean_args.size()) file << ", ";
        }
        file << ") {" << endl;

        vector<string> var_of_fun = var_or;
        for (size_t k = 0; k < clean_args.size(); ++k) {
            string arg = clean_args[k];
            if (arg != " " && !arg.empty()) {
                var_of_fun.push_back(arg);
                // Register typed params so dot-to-arrow works for class types
                if (k < f->arg_types.size() && !f->arg_types[k].empty()) {
                    variable_types[arg] = clean_type(f->arg_types[k]);
                }
            }
        }

        for (const auto& child : f->body) {
            print_tree(child, depth + 1, file, var_of_fun);
        }

        file << indent << "}" << endl;
    }

    else if (auto j = dynamic_pointer_cast<Jak>(node)) {
        file << indent << "if (" << clean_tokens_list(j->condition) << ") {" << endl;

        vector<string> var_true = var_or;
        for (const auto& child : j->true_branch) {
            print_tree(child, depth + 1, file, var_true);
        }

        file << indent << "}" << endl;

        if (!j->false_branch.empty()) {
            if (j->false_branch.size() == 1 && dynamic_pointer_cast<Jak>(j->false_branch[0])) {
                file << indent << "else ";
                print_tree(j->false_branch[0], depth, file, var_or);
            } else {
                file << indent << "else {" << endl;
                vector<string> var_false = var_or;
                for (const auto& child : j->false_branch) {
                    print_tree(child, depth + 1, file, var_false);
                }
                file << indent << "}" << endl;
            }
        }
    }

    else if (auto c = dynamic_pointer_cast<Cykl>(node)) {
        file << indent << "while (" << clean_tokens_list(c->condition) << ") {" << endl;

        vector<string> var_cycle = var_or;
        for (const auto& child : c->body) {
            print_tree(child, depth + 1, file, var_cycle);
        }

        file << indent << "}" << endl;
    }

    else if (auto t = dynamic_pointer_cast<Takt>(node)) {
        file << indent << "for(const auto &" << t->condition[0] << " : ";
        vector<string> rest_cond(t->condition.begin() + 1, t->condition.end());
        file << clean_tokens_list(rest_cond) << ") {" << endl;

        vector<string> var_loop = var_or;
        string loop_var = "";
        string old_type = "";
        bool had_old_type = false;
        if (!t->condition.empty()) {
            loop_var = t->condition[0];
            var_loop.push_back(loop_var);
            
            string collection_name = "";
            for (const auto& token : rest_cond) {
                size_t first_alpha = token.find_first_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_");
                if (first_alpha != string::npos) {
                    string id = token.substr(first_alpha);
                    while (!id.empty() && !isalnum(static_cast<unsigned char>(id.back())) && id.back() != '_') {
                        id.pop_back();
                    }
                    if (!id.empty()) {
                        collection_name = id;
                        break;
                    }
                }
            }
            if (!collection_name.empty() && variable_types.count(collection_name)) {
                string col_type = clean_type(variable_types[collection_name]);
                string elem_type = col_type;
                if (col_type.rfind("list<", 0) == 0 && col_type.back() == '>') {
                    elem_type = col_type.substr(5, col_type.length() - 6);
                }
                if (variable_types.count(loop_var)) {
                    old_type = variable_types[loop_var];
                    had_old_type = true;
                }
                variable_types[loop_var] = elem_type;
            }
        }

        for (const auto& child : t->body) {
            print_tree(child, depth + 1, file, var_loop);
        }

        if (!loop_var.empty()) {
            if (had_old_type) {
                variable_types[loop_var] = old_type;
            } else {
                variable_types.erase(loop_var);
            }
        }
        file << indent << "}" << endl;
    }

    else if (auto v = dynamic_pointer_cast<Variables>(node)) {
        file << indent;
        
        // Якщо це розпаковка кортежу (Structured Binding)
        if (!v->unpack_vars.empty()) {
            file << "auto [";
            for (size_t i = 0; i < v->unpack_vars.size(); ++i) {
                file << v->unpack_vars[i];
                if (i + 1 < v->unpack_vars.size()) {
                    file << ", ";
                }
            }
            file << "]";
        } 
        else {
            int inicializacia = 0;
            string base_name = v->name;
            size_t bracket_pos = v->name.find('[');
            if (bracket_pos != string::npos) {
                base_name = v->name.substr(0, bracket_pos);
            }

            if (verific_var(var_or, base_name) || base_name.rfind("nas.", 0) == 0 || base_name.find('.') != string::npos) {
                inicializacia = 1;
            } else {
                var_or.push_back(v->name);
                if (v->type != "auto") {
                    string resolved = clean_type(v->type);
                    if (!v->value.empty() && v->value[0] == "[" && v->type.find(':') == string::npos && v->type.find("dict") == string::npos) {
                        int bracket_depth_init = 0;
                        for (const auto& token : v->value) {
                            if (token == "[") bracket_depth_init++;
                            else if (token != " " && token != "\n") break;
                        }
                        int existing_layers = 0;
                        string temp = resolved;
                        while (temp.rfind("list<", 0) == 0 && temp.back() == '>') {
                            existing_layers++;
                            temp = temp.substr(5, temp.length() - 6);
                        }
                        while (bracket_depth_init > existing_layers) {
                            resolved = "list<" + resolved + ">";
                            existing_layers++;
                        }
                    }
                    variable_types[v->name] = resolved;
                } else if (!v->value.empty()) {
                    string first_tok = clean_expression_string(v->value[0]);
                    if (std::find(declared_classes.begin(), declared_classes.end(), v->value[0]) != declared_classes.end()) {
                        variable_types[v->name] = v->value[0];
                    } else if (std::find(declared_classes.begin(), declared_classes.end(), first_tok) != declared_classes.end()) {
                        variable_types[v->name] = first_tok;
                    } else if (v->value[0] == "cast") {
                        for (size_t k = 0; k < v->value.size(); ++k) {
                            if (v->value[k] == "," && k + 1 < v->value.size()) {
                                string c_t = clean_type(v->value[k + 1]);
                                if (c_t.rfind("std::shared_ptr<", 0) == 0 && c_t.back() == '>') {
                                    c_t = c_t.substr(16, c_t.length() - 17);
                                }
                                variable_types[v->name] = c_t;
                                break;
                            }
                        }
                    }
                }
            }

            if (inicializacia) {
                file << clean_token(v->name);
            } else {
                if (v->type != "auto") {
                    string resolved = clean_type(v->type);
                    if (!v->value.empty() && v->value[0] == "[" && v->type.find(':') == string::npos && v->type.find("dict") == string::npos) {
                        int bracket_depth_init = 0;
                        for (const auto& token : v->value) {
                            if (token == "[") bracket_depth_init++;
                            else if (token != " " && token != "\n") break;
                        }
                        int existing_layers = 0;
                        string temp = resolved;
                        while (temp.rfind("list<", 0) == 0 && temp.back() == '>') {
                            existing_layers++;
                            temp = temp.substr(5, temp.length() - 6);
                        }
                        while (bracket_depth_init > existing_layers) {
                            resolved = "list<" + resolved + ">";
                            existing_layers++;
                        }
                    }
                    file << resolved << " " << v->name;
                } else {
                    file << clean_type(v->type) << " " << v->name; 
                }
            }
        }

        // Виводимо значення (якщо воно є)
        if (!v->value.empty()) {
            file << " = ";
            bool is_list_init = (v->value[0] == "[");
            if (is_list_init) {
                for (const auto& val : v->value) {
                    if (val == "[") file << "{";
                    else if (val == "]") file << "}";
                    else file << clean_token(val);
                }
            } else {
                file << clean_tokens_list(v->value);
            }
            file << ";" << endl;
        }
        // Виводимо виклик функції (якщо він є)
        else if (!v->func.empty()) {
            bool use_variant_get = false;
            string tuple_type = "";
            
            if (!v->unpack_vars.empty() && function_returns.count(v->func[0].name)) {
                const auto& control_return = function_returns[v->func[0].name];
                if (control_return.size() > 1) { // It's a variant type
                    for (const auto& alt : control_return) {
                        if (alt.size() == v->unpack_vars.size()) {
                            use_variant_get = true;
                            if (alt.size() > 1) {
                                tuple_type = "std::tuple<";
                                for (size_t k = 0; k < alt.size(); ++k) {
                                    tuple_type += clean_type(alt[k]);
                                    if (k + 1 < alt.size()) {
                                        tuple_type += ", ";
                                    }
                                }
                                tuple_type += ">";
                            } else {
                                tuple_type = clean_type(alt[0]);
                            }
                            break;
                        }
                    }
                }
            }

            vector<string> clean_args;
            for (const auto& arg : v->func[0].arg_func) {
                if (arg != " " && arg != "," && !arg.empty()) {
                    clean_args.push_back(arg);
                }
            }

            if (v->func[0].name == "cast") {
                string target_t = clean_type(clean_args[1]);
                if (target_t.rfind("std::shared_ptr<", 0) == 0 && target_t.back() == '>') {
                    target_t = target_t.substr(16, target_t.length() - 17);
                }
                file << " = std::dynamic_pointer_cast<" << target_t << ">(" << clean_token(clean_args[0]) << ");" << endl;
            } else {
                string fn_expr = clean_expression_string(v->func[0].name);
                bool is_cls = (std::find(declared_classes.begin(), declared_classes.end(), v->func[0].name) != declared_classes.end() ||
                               std::find(declared_classes.begin(), declared_classes.end(), fn_expr) != declared_classes.end());
                if (use_variant_get) {
                    file << " = std::get<" << tuple_type << ">(" << v->func[0].name << "(";
                } else if (is_cls) {
                    file << " = std::make_shared<" << fn_expr << ">(";
                } else {
                    file << " = " << fn_expr << "(";
                }

                for (size_t k = 0; k < clean_args.size(); ++k) {
                    file << clean_token(clean_args[k]);
                    if (k + 1 < clean_args.size()) {
                        file << ", ";
                    }
                }

                if (use_variant_get) {
                    file << "));" << endl;
                } else {
                    file << ");" << endl;
                }
            }
        }
        else {
            file << ";" << endl;
        }
    }

    else if (auto call = dynamic_pointer_cast<Call_func>(node)) {
        vector<string> clean_args;
        for (const auto& arg : call->arg_func) {
            if (arg != " " && arg != "," && !arg.empty()) {
                clean_args.push_back(arg);
            }
        }

        if (call->name == "cast") {
            string target_t2 = clean_type(clean_args[1]);
            if (target_t2.rfind("std::shared_ptr<", 0) == 0 && target_t2.back() == '>') {
                target_t2 = target_t2.substr(16, target_t2.length() - 17);
            }
            file << indent << "std::dynamic_pointer_cast<" << target_t2 << ">(" << clean_token(clean_args[0]) << ");" << endl;
        } else {
            file << indent;
            string fn_expr = clean_expression_string(call->name);
            bool is_cls = (std::find(declared_classes.begin(), declared_classes.end(), call->name) != declared_classes.end() ||
                           std::find(declared_classes.begin(), declared_classes.end(), fn_expr) != declared_classes.end());
            if (is_cls) {
                file << "std::make_shared<" << fn_expr << ">(";
            } else {
                file << fn_expr << "(";
            }
            for (size_t k = 0; k < clean_args.size(); ++k) {
                file << clean_token(clean_args[k]);
                if (k + 1 < clean_args.size()) {
                    file << ", ";
                }
            }
            file << ");" << endl;
        }
    }
    
    else if (auto r = dynamic_pointer_cast<Return_node>(node)) {
        file << indent << "return " << clean_tokens_list(r->expr) << ";" << endl;
    }

    else if (auto b = dynamic_pointer_cast<Break_node>(node)) {
        file << indent << "break;" << endl;
    }
    
    else if (auto c = dynamic_pointer_cast<Continue_node>(node)) {
        file << indent << "continue;" << endl;
    }
    
    else if (auto n = dynamic_pointer_cast<Nic_node>(node)) {
        file << indent << "; // nic" << endl;
    }
    else if (auto f = dynamic_pointer_cast<Import>(node)) { 
        for (const auto& child : f->import_body) {
            print_tree(child, depth + 1, file, var_or);
        }
    } else if (auto f = dynamic_pointer_cast<Typ>(node)) {
        file << indent << "class " << f->name;
        if (f->podoba != "false") {
            file << " : public " << f->podoba;
        }
        file << " {" << endl;
        file << indent << "public:" << endl;
        
        // Collect class variables (fields) so methods don't auto-declare them
        vector<string> class_fields;
        for (const auto& member : f->body) {
            if (auto v = dynamic_pointer_cast<Variables>(member)) {
                class_fields.push_back(v->name);
            }
        }
        
        // Print member variables (fields)
        for (const auto& member : f->body) {
            if (auto v = dynamic_pointer_cast<Variables>(member)) {
                string f_type = clean_type(v->type);
                if (v->type != "auto" && !v->value.empty() && v->value[0] == "[" && v->type.find(':') == string::npos && v->type.find("dict") == string::npos) {
                    int bracket_depth_init = 0;
                    for (const auto& token : v->value) {
                        if (token == "[") bracket_depth_init++;
                        else if (token != " " && token != "\n") break;
                    }
                    int existing_layers = 0;
                    string temp = f_type;
                    while (temp.rfind("list<", 0) == 0 && temp.back() == '>') {
                        existing_layers++;
                        temp = temp.substr(5, temp.length() - 6);
                    }
                    while (bracket_depth_init > existing_layers) {
                        f_type = "list<" + f_type + ">";
                        existing_layers++;
                    }
                }
                variable_types[v->name] = f_type;
                file << indent << "  " << f_type << " " << v->name;
                if (!v->value.empty()) {
                    file << " = ";
                    bool is_list_init = (v->value[0] == "[");
                    for (const auto& val : v->value) {
                        if (is_list_init) {
                            if (val == "[") file << "{";
                            else if (val == "]") file << "}";
                            else file << clean_token(val);
                        } else {
                            file << clean_token(val);
                        }
                    }
                }
                file << ";" << endl;
            }
        }
        
        // Print methods and constructors
        for (const auto& member : f->body) {
            if (auto meth = dynamic_pointer_cast<Func_create>(member)) {
                vector<string> clean_args;
                for (const auto& arg : meth->arg_func) {
                    if (arg != " " && arg != "," && !arg.empty()) {
                        clean_args.push_back(arg);
                    }
                }
                
                // Build template list — only untyped params become T0, T1...
                vector<size_t> tmpl_idxs;
                for (size_t k = 0; k < clean_args.size(); ++k) {
                    bool typed = (k < meth->arg_types.size() && !meth->arg_types[k].empty());
                    if (!typed) tmpl_idxs.push_back(k);
                }

                file << indent << "  ";
                if (!tmpl_idxs.empty()) {
                    file << "template <";
                    for (size_t j = 0; j < tmpl_idxs.size(); ++j) {
                        file << "typename T" << tmpl_idxs[j];
                        if (j + 1 < tmpl_idxs.size()) file << ", ";
                    }
                    file << "> ";
                }

                // Constructor vs regular method
                if (meth->name == f->name) {
                    file << meth->name << "(";
                } else {
                    // C++ forbids 'virtual' on template methods or methods with deduced 'auto' return type
                    string ret_t = type_of_fun(meth->control_return, meth->body);
                    if (tmpl_idxs.empty() && ret_t != "auto") {
                        file << "virtual ";
                    }
                    file << ret_t << " " << meth->name << "(";
                }

                for (size_t k = 0; k < clean_args.size(); ++k) {
                    bool typed = (k < meth->arg_types.size() && !meth->arg_types[k].empty());
                    if (typed) {
                        file << clean_type(meth->arg_types[k]) << " " << clean_args[k];
                    } else {
                        file << "T" << k << " " << clean_args[k];
                    }
                    if (k + 1 < clean_args.size()) file << ", ";
                }
                // For constructors of derived classes, emit base class initializer
                // so C++ doesn't complain about missing base constructor call.
                if (meth->name == f->name && f->podoba != "false") {
                    file << ") : " << f->podoba << "() {" << endl;
                } else {
                    file << ") {" << endl;
                }
                
                // Setup variable scope inside the method.
                vector<string> var_of_meth = class_fields;
                for (size_t k = 0; k < clean_args.size(); ++k) {
                    var_of_meth.push_back(clean_args[k]);
                    // Register typed params so dot-to-arrow works for class types
                    if (k < meth->arg_types.size() && !meth->arg_types[k].empty()) {
                        variable_types[clean_args[k]] = clean_type(meth->arg_types[k]);
                    }
                }
                var_of_meth.push_back("nas");
                
                // Print method body
                for (const auto& child : meth->body) {
                    print_tree(child, depth + 2, file, var_of_meth);
                }
                file << indent << "  }" << endl;
            }
        }
        // If the class has an explicit constructor, add a protected default
        // constructor so derived classes can use `: Parent()` initializer.
        bool has_constructor = false;
        for (const auto& member : f->body) {
            if (auto meth = dynamic_pointer_cast<Func_create>(member)) {
                if (meth->name == f->name) { has_constructor = true; break; }
            }
        }
        if (has_constructor) {
            file << indent << "protected:" << endl;
            file << indent << "  " << f->name << "() = default;" << endl;
            file << indent << "public:" << endl;
        }
        
        file << indent << "  virtual ~" << f->name << "() = default;" << endl;
        file << indent << "};" << endl;
    }  

    else {
       
    }

    for (const auto& child : node->rekurzia) {
        print_tree(child, depth + 1, file, var_or);
    }
}



static void collect_all_classes(const vector<shared_ptr<AST>>& nodes, const string& ns_prefix = "") {
    for (const auto& node : nodes) {
        if (auto t = dynamic_pointer_cast<Typ>(node)) {
            declared_classes.push_back(t->name);
            if (!ns_prefix.empty()) {
                declared_classes.push_back(ns_prefix + "::" + t->name);
                declared_classes.push_back(ns_prefix + "." + t->name);
            }
        } else if (auto imp = dynamic_pointer_cast<Import>(node)) {
            if (std::find(imported_namespaces.begin(), imported_namespaces.end(), imp->import_name) == imported_namespaces.end()) {
                imported_namespaces.push_back(imp->import_name);
            }
            collect_all_classes(imp->import_body, imp->import_name);
        }
    }
}

void Interpreter::print_ast(const AST& tree) {
    declared_classes.clear();
    imported_namespaces.clear();
    variable_types.clear();
    collect_all_classes(tree.rekurzia);

    function_returns.clear();
    for (const auto& node : tree.rekurzia) {
        if (auto f = dynamic_pointer_cast<Func_create>(node)) {
            function_returns[f->name] = f->control_return;
        }
    }

    ofstream MyFile("origin.cpp");
    import_data(MyFile);

    // Emit forward declarations for top-level classes
    for (const auto& node : tree.rekurzia) {
        if (auto t = dynamic_pointer_cast<Typ>(node)) {
            MyFile << "class " << t->name << ";" << endl;
        }
    }

    print_baza(tree.rekurzia, MyFile);
    
    MyFile << endl;

    vector<string> dummy_vars;

    // Emit class (typ) definitions BEFORE function bodies so that
    // functions referencing class types (e.g. make_shared<Student>) can see them.
    for (const auto& node : tree.rekurzia) {
        if (auto f = dynamic_pointer_cast<Typ>(node)) {
            print_tree(node, 0, MyFile, dummy_vars);
            MyFile << endl;
        }
    }

    for (const auto& node : tree.rekurzia) {
        if (auto f = dynamic_pointer_cast<Import>(node)) {
            MyFile << "namespace " << f->import_name << " {" << endl;
            print_tree(f, 0, MyFile, dummy_vars);
            MyFile << endl;
            MyFile << "}" << endl;
        }
    }

    for (const auto& node : tree.rekurzia) {
        if (auto f = dynamic_pointer_cast<Func_create>(node)) {
            print_tree(node, 0, MyFile, dummy_vars);
            MyFile << endl;
        }
    }


    // 3. global
    MyFile << "int main(int argc, char* argv[]) {" << endl;
    MyFile << "  arg.clear();" << endl;
    MyFile << "  for (int i = 0; i < argc; ++i) {" << endl;
    MyFile << "    arg.append(argv[i]);" << endl;
    MyFile << "  }" << endl;

    vector<string> variables_or;
    variables_or.push_back("arg");
    for (const auto& node : tree.rekurzia) {
        if (dynamic_pointer_cast<Func_create>(node) || dynamic_pointer_cast<Import>(node) || dynamic_pointer_cast<Typ>(node)) {
            continue;
        }
        print_tree(node, 1, MyFile, variables_or); 
    }

    MyFile << "    return 0;" << endl;
    MyFile << "}" << endl;

    MyFile.close();
}
