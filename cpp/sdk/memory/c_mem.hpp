#ifndef C_MEM_HPP
#define C_MEM_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

class c_mem {
public:
    static bool read(uintptr_t address, void* out, size_t size);
    static bool write(uintptr_t address, const void* data, size_t size);

    template <typename T>
    static bool read_value(uintptr_t address, T& out)
    {
        static_assert(std::is_trivially_copyable<T>::value, "pod only");
        return read(address, &out, sizeof(T));
    }

    template <typename T>
    static bool read(uintptr_t address, T& out)
    {
        return read_value(address, out);
    }

    template <typename T>
    static T get(uintptr_t address)
    {
        T out{};
        read_value(address, out);
        return out;
    }

    template <typename T>
    static bool write_value(uintptr_t address, const T& value)
    {
        static_assert(std::is_trivially_copyable<T>::value, "pod only");
        return write(address, &value, sizeof(T));
    }

    static bool is_object(const void* object);
    static void* klass(const void* object);
    static std::string klass_name_from_klass(void* klass);
    static std::string klass_name(const void* object);
    static std::string read_string(void* il2cpp_string, int max_length = 512);
};

#endif
