#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <initializer_list>
#include <algorithm>
#include <chrono>
#include <variant>
#include <tuple>
#include <type_traits>
#include <map>
#include <memory>
#include <cctype>
#include <cstdlib>
#ifndef _WIN32
#include <sys/wait.h>
#endif

// Forward declaration of Variant
template <typename... Args>
class Variant;

using namespace std;

// Alias types to prevent Lexer renames
using int_t = int;
using double_t = double;
using float_t = float;
using char_t = char;
using bool_t = bool;
using string_t = std::string;

// ============================================================================
// TYPE CONVERSIONS — string(x), int(x), double(x), float(x), bool(x)
// Uniform Python-style casting. In generated C++, string(x) is emitted as
// ori_str(x) by the transpiler to avoid conflict with std::string type name.
// ============================================================================

template <typename T,
          typename = std::enable_if_t<std::is_arithmetic_v<T>>>
inline std::string ori_str(T x) {
    if constexpr (std::is_same_v<T, bool>)
        return x ? "true" : "false";
    else if constexpr (std::is_same_v<T, char>)
        return std::string(1, x);
    else
        return std::to_string(x);
}
inline std::string ori_str(const std::string& x) { return x; }
inline std::string ori_str(const char* x)         { return std::string(x); }

// string → number conversions (used when casting string to numeric type)
inline int    ori_int   (const std::string& x) { return std::stoi(x); }
inline double ori_double(const std::string& x) { return std::stod(x); }
inline float  ori_float (const std::string& x) { return std::stof(x); }
inline bool   ori_bool  (const std::string& x) {
    return !x.empty() && x != "false" && x != "0";
}

// ============================================================================
// 1. CORE META-PROGRAMMING HELPERS
// ============================================================================

// Check if type supports subscript operator []
template <typename T, typename = void>
struct has_subscript : std::false_type {};

template <typename T>
struct has_subscript<T, std::void_t<decltype(std::declval<T>()[0])>> : std::true_type {};

template <typename T>
inline constexpr bool has_subscript_v = has_subscript<T>::value;

// Extract element type for container, or type itself if not a container
template <typename T, typename = void>
struct element_type_or_self {
    using type = T;
};

template <typename T>
struct element_type_or_self<T, std::void_t<decltype(std::declval<T>()[0])>> {
    using type = std::decay_t<decltype(std::declval<T>()[0])>;
};

// Check if type contains an iterator type
template <typename T, typename = void>
struct iterator_type_or_dummy {
    using type = int*;
};

template <typename T>
struct iterator_type_or_dummy<T, std::void_t<typename T::const_iterator>> {
    using type = typename T::const_iterator;
};

// Template pack filtering for unique types
template <typename... Ts>
struct type_pack {};

template <typename Pack, typename T>
struct append_if_unique;

template <typename... Ts, typename T>
struct append_if_unique<type_pack<Ts...>, T> {
private:
    template <typename U, typename... Us>
    struct contains : std::false_type {};
    
    template <typename U, typename V, typename... Us>
    struct contains<U, V, Us...> : std::conditional_t<std::is_same_v<U, V>, std::true_type, contains<U, Us...>> {};

public:
    using type = std::conditional_t<contains<T, Ts...>::value,
                                    type_pack<Ts...>,
                                    type_pack<Ts..., T>>;
};

template <typename InputPack, typename OutputPack>
struct filter_duplicates;

template <typename OutputPack>
struct filter_duplicates<type_pack<>, OutputPack> {
    using type = OutputPack;
};

template <typename T, typename... Ts, typename OutputPack>
struct filter_duplicates<type_pack<T, Ts...>, OutputPack> {
    using type = typename filter_duplicates<type_pack<Ts...>, typename append_if_unique<OutputPack, T>::type>::type;
};

template <typename... Ts>
using unique_types_t = typename filter_duplicates<type_pack<Ts...>, type_pack<>>::type;

template <typename Pack>
struct pack_to_variant;

template <typename... Us>
struct pack_to_variant<type_pack<Us...>> {
    using type = std::conditional_t<sizeof...(Us) == 1,
                                    typename std::tuple_element<0, std::tuple<Us...>>::type,
                                    Variant<Us...>>;
};

// Check if type has tuple index element
template <typename T, size_t I, typename = void>
struct has_tuple_index : std::false_type {};

template <typename T, size_t I>
struct has_tuple_index<T, I, std::void_t<typename std::tuple_element<I, T>::type>> : std::true_type {};

template <typename T, size_t I>
inline constexpr bool has_tuple_index_v = has_tuple_index<T, I>::value;

// Metaprogramming tuple size search
template <typename... Ts>
struct find_tuple_size;

template <>
struct find_tuple_size<> {
    static constexpr size_t value = 1;
};

template <typename T, typename... Ts>
struct find_tuple_size<T, Ts...> {
private:
    template <typename U, typename = void>
    struct get_size : std::integral_constant<size_t, 1> {};

    template <typename U>
    struct get_size<U, std::void_t<decltype(std::tuple_size<U>::value)>> : std::integral_constant<size_t, std::tuple_size<U>::value> {};

public:
    static constexpr size_t value = get_size<T>::value > 1 ? get_size<T>::value : find_tuple_size<Ts...>::value;
};

// Metaprogramming tuple element type lookup
template <size_t I, typename... Ts>
struct find_tuple_element;

template <size_t I>
struct find_tuple_element<I> {
    using type = void;
};

template <size_t I, typename T, typename... Ts>
struct find_tuple_element<I, T, Ts...> {
private:
    template <typename U, typename = void>
    struct get_elem { using type = void; };

    template <typename U>
    struct get_elem<U, std::void_t<typename std::tuple_element<I, U>::type>> {
        using type = typename std::tuple_element<I, U>::type;
    };

public:
    using type = typename std::conditional_t<!std::is_same_v<typename get_elem<T>::type, void>,
                                             typename get_elem<T>::type,
                                             typename find_tuple_element<I, Ts...>::type>;
};

// ============================================================================
// 2. VARIANT TYPE IMPLEMENTATION
// ============================================================================

template <typename... Args>
class Variant : public std::variant<Args...> {
public:
    using std::variant<Args...>::variant;
    using std::variant<Args...>::operator=;

    auto operator[](size_t index) const {
        using ReturnType = typename pack_to_variant<unique_types_t<typename element_type_or_self<Args>::type...>>::type;
        return std::visit([index](const auto& val) -> ReturnType {
            using V = std::decay_t<decltype(val)>;
            if constexpr (has_subscript_v<V>) {
                return ReturnType(val[index]);
            } else {
                std::cerr << "Помилка виконання: Спроба індексації типу, що не підтримує []!" << std::endl;
                exit(1);
                return ReturnType{};
            }
        }, *this);
    }

    // Dynamic Range Iterator Support for takt loops over Variant
    class const_iterator {
    private:
        using IterVar = std::variant<typename iterator_type_or_dummy<Args>::type...>;
        IterVar iter;

    public:
        const_iterator(IterVar it) : iter(it) {}

        const_iterator& operator++() {
            std::visit([](auto& it) {
                if constexpr (!std::is_pointer_v<std::decay_t<decltype(it)>>) {
                    ++it;
                }
            }, iter);
            return *this;
        }

        bool operator!=(const const_iterator& other) const {
            return std::visit([&other](const auto& it1) {
                using I1 = std::decay_t<decltype(it1)>;
                return std::visit([&it1](const auto& it2) {
                    using I2 = std::decay_t<decltype(it2)>;
                    if constexpr (std::is_same_v<I1, I2>) {
                        return it1 != it2;
                    } else {
                        return true;
                    }
                }, other.iter);
            }, iter);
        }

        auto operator*() const {
            // int[] abo int дає просто int, а не Variant<int, int>
            using ElemType = typename pack_to_variant<unique_types_t<typename element_type_or_self<Args>::type...>>::type;
            return std::visit([](const auto& it) -> ElemType {
                using I = std::decay_t<decltype(it)>;
                if constexpr (std::is_pointer_v<I>) {
                    std::cerr << "Помилка виконання: Спроба розіменування невалідного ітератора!" << std::endl;
                    exit(1);
                    return ElemType();
                } else {
                    return ElemType(*it);
                }
            }, iter);
        }
    };

    const_iterator begin() const {
        using IterVar = std::variant<typename iterator_type_or_dummy<Args>::type...>;
        return std::visit([](const auto& container) -> const_iterator {
            using C = std::decay_t<decltype(container)>;
            if constexpr (has_subscript_v<C>) {
                return const_iterator(IterVar(container.begin()));
            } else {
                std::cerr << "Помилка виконання: Спроба ітерації по типу, що не підтримує обхід!" << std::endl;
                exit(1);
                return const_iterator(IterVar{});
            }
        }, *this);
    }

    const_iterator end() const {
        using IterVar = std::variant<typename iterator_type_or_dummy<Args>::type...>;
        return std::visit([](const auto& container) -> const_iterator {
            using C = std::decay_t<decltype(container)>;
            if constexpr (has_subscript_v<C>) {
                return const_iterator(IterVar(container.end()));
            } else {
                return const_iterator(IterVar{});
            }
        }, *this);
    }
};

// Global Variant structured binding get<I> helper
template <size_t I, typename... Args>
auto get(const Variant<Args...>& var) {
    using ElemType = typename find_tuple_element<I, Args...>::type;
    return std::visit([](const auto& val) -> ElemType {
        using V = std::decay_t<decltype(val)>;
        if constexpr (has_tuple_index_v<V, I>) {
            return std::get<I>(val);
        } else {
            std::cerr << "Помилка виконання: Спроба розпаковки Variant з неактивним кортежем!" << std::endl;
            exit(1);
            return ElemType();
        }
    }, var);
}

// Specializations inside std namespace for Variant structured bindings
namespace std {
    template <typename... Args>
    struct tuple_size<Variant<Args...>> : integral_constant<size_t, find_tuple_size<Args...>::value> {};

    template <size_t I, typename... Args>
    struct tuple_element<I, Variant<Args...>> {
        using type = typename find_tuple_element<I, Args...>::type;
    };
}

// ============================================================================
// 3. LIST TYPE IMPLEMENTATION
// ============================================================================

template <typename T>
class myArray {
private:
    std::vector<T> data;

public:
    // За цими типами Variant розуміє, що список можна перебирати в takt
    using iterator = typename std::vector<T>::iterator;
    using const_iterator = typename std::vector<T>::const_iterator;

    myArray() = default;
    myArray(std::initializer_list<T> init) : data(init) {}

    void append(const T& val) {
        data.push_back(val);
    }

    template <typename A, typename... Args>
    void append(const std::variant<A, Args...>& var) {
        std::visit([this](const auto& val) {
            using V = std::decay_t<decltype(val)>;
            if constexpr (std::is_convertible_v<V, T>) {
                this->data.push_back(static_cast<T>(val));
            } else {
                std::cerr << "Помилка виконання: Несумісний тип при додаванні в список!" << std::endl;
                exit(1);
            }
        }, var);
    }

    template <typename A, typename... Args>
    void append(const Variant<A, Args...>& var) {
        std::visit([this](const auto& val) {
            using V = std::decay_t<decltype(val)>;
            if constexpr (std::is_convertible_v<V, T>) {
                this->data.push_back(static_cast<T>(val));
            } else {
                std::cerr << "Помилка виконання: Несумісний тип при додаванні в список!" << std::endl;
                exit(1);
            }
        }, var);
    }

    // Типи беремо з vector, бо vector<bool> не вміє повертати bool&
    typename std::vector<T>::reference operator[](size_t index) {
        return data[index];
    }
    typename std::vector<T>::const_reference operator[](size_t index) const {
        return data[index];
    }

    size_t size() const {
        return data.size();
    }

    void clear() {
        data.clear();
    }

    bool empty() const {
        return data.empty();
    }

    void erase(size_t index) {
        if (index < data.size()) {
            data.erase(data.begin() + index);
        }
    }

    auto begin() { return data.begin(); }
    auto end() { return data.end(); }
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
};

template <typename T>
using list = myArray<T>;

// Список без вказаного типу: x = [1, 2, 3]
template <typename... T>
auto ori_zoznam(T... prvky) {
    using Spolocny = std::common_type_t<T...>;
    using Prvok = std::conditional_t<std::is_same_v<Spolocny, const char*>, std::string, Spolocny>;
    return myArray<Prvok>{static_cast<Prvok>(prvky)...};
}

// Доступ через крапку, коли компілятор не знає типу значення (параметр без типу,
// результат функції без типу): об'єкти класів і вказівники розіменовуються,
// літерал "текст" стає рядком, усе інше повертається як є.
template <typename T>
struct je_smernik : std::is_pointer<T> {};
template <typename T>
struct je_smernik<std::shared_ptr<T>> : std::true_type {};

template <typename T>
decltype(auto) ori_ref(T&& x) {
    using V = std::decay_t<T>;
    if constexpr (std::is_same_v<V, const char*> || std::is_same_v<V, char*>) {
        return std::string(x);
    } else if constexpr (je_smernik<V>::value) {
        return (*x);
    } else {
        return std::forward<T>(x);
    }
}

// ============================================================================
// Text and Character Helpers / Текстові та Символьні Хелпери
// ============================================================================

inline bool is_digit(char c) {
    return std::isdigit(static_cast<unsigned char>(c));
}
inline bool is_digit(const std::string& s) {
    return !s.empty() && std::isdigit(static_cast<unsigned char>(s[0]));
}

inline bool is_alpha(char c) {
    return std::isalpha(static_cast<unsigned char>(c));
}
inline bool is_alpha(const std::string& s) {
    return !s.empty() && std::isalpha(static_cast<unsigned char>(s[0]));
}

inline bool is_space(char c) {
    return std::isspace(static_cast<unsigned char>(c));
}
inline bool is_space(const std::string& s) {
    return !s.empty() && std::isspace(static_cast<unsigned char>(s[0]));
}

inline bool is_alnum(char c) {
    return std::isalnum(static_cast<unsigned char>(c));
}
inline bool is_alnum(const std::string& s) {
    return !s.empty() && std::isalnum(static_cast<unsigned char>(s[0]));
}

inline std::string riadok_replace(std::string text, const std::string& old_str, const std::string& new_str) {
    if (old_str.empty()) return text;
    size_t pos = 0;
    while ((pos = text.find(old_str, pos)) != std::string::npos) {
        text.replace(pos, old_str.length(), new_str);
        pos += new_str.length();
    }
    return text;
}

inline std::string riadok_trim(const std::string& s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, (last - first + 1));
}

inline myArray<std::string> riadok_split(const std::string& text, const std::string& delimiter) {
    myArray<std::string> tokens;
    if (delimiter.empty()) {
        for (char c : text) {
            tokens.append(std::string(1, c));
        }
        return tokens;
    }
    size_t prev = 0, pos = 0;
    while ((pos = text.find(delimiter, prev)) != std::string::npos) {
        tokens.append(text.substr(prev, pos - prev));
        prev = pos + delimiter.length();
    }
    tokens.append(text.substr(prev));
    return tokens;
}


// ============================================================================
// 4.1 Map
// ============================================================================

template <typename K, typename V>
class dict {
private:
    std::map<K, V> data;

public:
    dict() = default;

    dict(std::initializer_list<std::pair<const K, V>> init) : data(init) {}

    V& operator[](const K& key) {
        return data[key];
    }

    const V& at(const K& key) const {
        return data.at(key);
    }

    bool has_key(const K& key) const {
        return data.find(key) != data.end();
    }

    void erase(const K& key) {
        data.erase(key);
    }

    void clear() {
        data.clear();
    }

    size_t size() const {
        return data.size();
    }

    bool empty() const {
        return data.empty();
    }

    auto begin() { return data.begin(); }
    auto end() { return data.end(); }
    auto begin() const { return data.begin(); }
    auto end() const { return data.end(); }
};



// ============================================================================
// 4. TYPE CONVERSION FUNCTIONS (Casting)
// ============================================================================

template <typename T>
int _int(T val) {
    return static_cast<int>(val);
}
inline int _int(const string& val) {
    return stoi(val);
}
inline int _int(const char* val) {
    return stoi(val);
}

template <typename T>
char _char(T val) {
    return static_cast<char>(val);
}
inline char _char(const string& val) {
    if (val.empty()) return '\0';
    return val[0];
}
inline char _char(const char* val) {
    if (!val || val[0] == '\0') return '\0';
    return val[0];
}

template <typename T>
double _double(T val) {
    return static_cast<double>(val);
}
inline double _double(const string& val) {
    return stod(val);
}
inline double _double(const char* val) {
    return stod(val);
}

template <typename T>
string _string(T val) {
    if constexpr (std::is_same_v<T, bool>) return val ? "true" : "false";
    else if constexpr (std::is_same_v<T, char>) return string(1, val);
    else return to_string(val);
}
inline string _string(const string& val) {
    return val;
}
inline string _string(const char* val) {
    return string(val);
}

template <typename T>
float _float(T val) {
    return static_cast<float>(val);
}
inline float _float(const string& val) {
    return stof(val);
}
inline float _float(const char* val) {
    return stof(val);
}

template <typename T>
bool _bool(T val) {
    return static_cast<bool>(val);
}
inline bool _bool(const string& val) {
    return ori_bool(val);
}
inline bool _bool(const char* val) {
    return ori_bool(val);
}

// Advanced string casts
template <typename T>
std::string _string(const myArray<T>& arr) {
    std::string res = "[";
    for (size_t i = 0; i < arr.size(); ++i) {
        res += _string(arr[i]);
        if (i + 1 < arr.size()) {
            res += ", ";
        }
    }
    res += "]";
    return res;
}

template <typename... Args>
std::string _string(const std::variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return _string(val);
    }, var);
}

template <typename... Args>
std::string _string(const Variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return _string(val);
    }, var);
}

template <typename... Us>
std::string _string(const std::tuple<Us...>& t) {
    std::string res = "(";
    std::apply([&res](const auto&... args) {
        size_t n = 0;
        ((res += _string(args) + (++n < sizeof...(args) ? ", " : "")), ...);
    }, t);
    res += ")";
    return res;
}

// Variant casting functions
template <typename... Args>
int _int(const std::variant<Args...>& var) {
    return std::visit([](const auto& val) {
        using V = std::decay_t<decltype(val)>;
        if constexpr (std::is_convertible_v<V, int> || std::is_same_v<V, std::string> || std::is_same_v<V, const char*>) {
            return _int(val);
        } else {
            std::cerr << "Помилка виконання: Неможливо перетворити цей тип на int!" << std::endl;
            exit(1);
            return 0;
        }
    }, var);
}

template <typename... Args>
int _int(const Variant<Args...>& var) {
    return std::visit([](const auto& val) {
        using V = std::decay_t<decltype(val)>;
        if constexpr (std::is_convertible_v<V, int> || std::is_same_v<V, std::string> || std::is_same_v<V, const char*>) {
            return _int(val);
        } else {
            std::cerr << "Помилка виконання: Неможливо перетворити цей тип на int!" << std::endl;
            exit(1);
            return 0;
        }
    }, var);
}

template <typename... Args>
double _double(const std::variant<Args...>& var) {
    return std::visit([](const auto& val) {
        using V = std::decay_t<decltype(val)>;
        if constexpr (std::is_convertible_v<V, double> || std::is_same_v<V, std::string> || std::is_same_v<V, const char*>) {
            return _double(val);
        } else {
            std::cerr << "Помилка виконання: Неможливо перетворити цей тип на double!" << std::endl;
            exit(1);
            return 0.0;
        }
    }, var);
}

template <typename... Args>
double _double(const Variant<Args...>& var) {
    return std::visit([](const auto& val) {
        using V = std::decay_t<decltype(val)>;
        if constexpr (std::is_convertible_v<V, double> || std::is_same_v<V, std::string> || std::is_same_v<V, const char*>) {
            return _double(val);
        } else {
            std::cerr << "Помилка виконання: Неможливо перетворити цей тип на double!" << std::endl;
            exit(1);
            return 0.0;
        }
    }, var);
}

// ============================================================================
// 5. STREAM OSTREAM INSERTION OPERATORS (Printing)
// ============================================================================

// Оголошення наперед, щоб вкладені типи (список словників, кортеж списків) бачили одне одного
template <typename T>
std::ostream& operator<<(std::ostream& os, const myArray<T>& arr);
template <typename K, typename V>
std::ostream& operator<<(std::ostream& os, const dict<K, V>& d);
template <typename... Us>
std::ostream& operator<<(std::ostream& os, const std::tuple<Us...>& t);

template <typename K, typename V>
std::ostream& operator<<(std::ostream& os, const dict<K, V>& d) {
    os << "{";
    bool prvy = true;
    for (const auto& par : d) {
        if (!prvy) os << ", ";
        prvy = false;
        os << par.first << ": " << par.second;
    }
    return os << "}";
}

template <typename... Us>
std::ostream& operator<<(std::ostream& os, const std::tuple<Us...>& t) {
    os << "(";
    std::apply([&os](const auto&... prvky) {
        size_t n = 0;
        ((os << prvky << (++n < sizeof...(prvky) ? ", " : "")), ...);
    }, t);
    return os << ")";
}

template<typename T>
std::ostream& operator<<(std::ostream& os, const myArray<T>& arr) {
    os << "[";
    for (size_t i = 0; i < arr.size(); ++i) {
        os << arr[i];
        if (i + 1 < arr.size()) {
            os << ", ";
        }
    }
    os << "]";
    return os;
}

template<typename T, typename... Args>
std::ostream& operator<<(std::ostream& os, const std::variant<T, Args...>& var) {
    os << _string(var);
    return os;
}

template<typename T, typename... Args>
std::ostream& operator<<(std::ostream& os, const Variant<T, Args...>& var) {
    os << _string(var);
    return os;
}

// ============================================================================
// 6. TYPE CHECKING FUNCTIONS
// ============================================================================

template <typename T>
bool is_int(const T&) {
    return std::is_same_v<std::decay_t<T>, int>;
}
template <typename... Args>
bool is_int(const std::variant<Args...>& var) {
    return std::holds_alternative<int>(var);
}
template <typename... Args>
bool is_int(const Variant<Args...>& var) {
    return std::holds_alternative<int>(var);
}

template <typename T>
bool is_double(const T&) {
    return std::is_same_v<std::decay_t<T>, double>;
}
template <typename... Args>
bool is_double(const std::variant<Args...>& var) {
    return std::holds_alternative<double>(var);
}
template <typename... Args>
bool is_double(const Variant<Args...>& var) {
    return std::holds_alternative<double>(var);
}

template <typename T>
bool is_string(const T&) {
    return std::is_same_v<std::decay_t<T>, std::string> || std::is_same_v<std::decay_t<T>, const char*>;
}
template <typename... Args>
bool is_string(const std::variant<Args...>& var) {
    return std::holds_alternative<std::string>(var);
}
template <typename... Args>
bool is_string(const Variant<Args...>& var) {
    return std::holds_alternative<std::string>(var);
}

template <typename T>
bool is_list(const T&) {
    return false;
}
template <typename U>
bool is_list(const myArray<U>&) {
    return true;
}
template <typename... Args>
bool is_list(const std::variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return is_list(val);
    }, var);
}
template <typename... Args>
bool is_list(const Variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return is_list(val);
    }, var);
}

template <typename T>
bool is_tuple(const T&) {
    return false;
}
template <typename... Us>
bool is_tuple(const std::tuple<Us...>&) {
    return true;
}
template <typename... Args>
bool is_tuple(const std::variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return is_tuple(val);
    }, var);
}
template <typename... Args>
bool is_tuple(const Variant<Args...>& var) {
    return std::visit([](const auto& val) {
        return is_tuple(val);
    }, var);
}

// ============================================================================
// 7. STANDARD RUNTIME UTILITIES
// ============================================================================

// Повідомлення про помилку: як print, але в stderr
inline void print_chyba(const std::string& text) {
    std::cout.flush();
    std::cerr << text << std::endl;
}

// Змінна середовища або "", якщо її немає
inline std::string prostredie(const std::string& name) {
    const char* hodnota = std::getenv(name.c_str());
    return hodnota ? hodnota : "";
}

// Запускає програму і повертає її код завершення. Перший елемент — програма, далі аргументи.
inline int spustit(const myArray<std::string>& prikaz) {
    std::string text;
    for (const auto& cast : prikaz) {
        if (!text.empty()) text += " ";
#ifdef _WIN32
        text += "\"" + cast + "\"";
#else
        // В одинарних лапках оболонка нічого не змінює; саму лапку закриваємо й екрануємо
        text += "'" + riadok_replace(cast, "'", "'\\''") + "'";
#endif
    }
    std::cout.flush();
#ifdef _WIN32
    return std::system(("\"" + text + "\"").c_str());
#else
    int stav = std::system(text.c_str());
    if (WIFSIGNALED(stav)) return 128 + WTERMSIG(stav);
    return WEXITSTATUS(stav);
#endif
}

// Range functions
template <typename T>
class Range {
private:
    T start_val, end_val, step_val;
public:
    Range(T start, T end, T step) : start_val(start), end_val(end), step_val(step) {}
    struct Iterator {
        T value;
        T step;
        bool operator!=(const Iterator& other) const {
            return step > 0 ? value < other.value : value > other.value;
        }
        T operator*() const { return value; }
        Iterator& operator++() { value += step; return *this; }
    };
    Iterator begin() const { return Iterator{start_val, step_val}; }
    Iterator end() const { return Iterator{end_val, step_val}; }
};
// Цілі межі завжди знакові: size() повертає беззнакове число, і тоді i - 1 при i = 0
// ставало б величезним
template <typename T, bool = std::is_integral_v<T>>
struct range_cislo { using type = T; };
template <typename T>
struct range_cislo<T, true> { using type = std::make_signed_t<T>; };

// Перевантаження функцій для зручності; межі можуть бути різних типів: range(0, x.size())
template <typename A, typename B, typename C = int>
auto range(A start, B end, C step = 1) {
    using T = std::common_type_t<typename range_cislo<A>::type,
                                 typename range_cislo<B>::type,
                                 typename range_cislo<C>::type>;
    return Range<T>(static_cast<T>(start), static_cast<T>(end), static_cast<T>(step));
}
template <typename B>
auto range(B end) {
    return range(0, end);
}


// Console input class and object
class Console_Origin {
public:
    int scan_int(const string &text) {
        int cislo;
        cout << text;
        cin >> cislo;
        return cislo;
    }
    int scan_int() {
        int cislo;
        cin >> cislo;
        return cislo;
    }
    double scan_double(const string &text) {
        double cislo;
        cout << text;
        cin >> cislo;
        return cislo;
    }
    double scan_double() {
        double cislo;
        cin >> cislo;
        return cislo;
    }
    float scan_float(const string &text) {
        float cislo;
        cout << text;
        cin >> cislo;
        return cislo;
    }
    float scan_float() {
        float cislo;
        cin >> cislo;
        return cislo;
    }
    char scan_char(const string &text) {
        cout << text;
        return scan_char();
    }
    char scan_char() {
        char znak = '\0';
        cin >> znak;
        return znak;
    }
    bool scan_bool(const string &text) {
        cout << text;
        return scan_bool();
    }
    bool scan_bool() {
        string slovo;
        cin >> slovo;
        return slovo == "true" || slovo == "1";
    }
    string scan_string(const string &text) {
        string riadok;
        cout << text;
        cin >> std::ws;
        getline(std::cin, riadok);
        return riadok;
    }
    string scan_string() {
        string riadok;
        cin >> std::ws;
        getline(std::cin, riadok);
        return riadok;
    }
};

Console_Origin console;