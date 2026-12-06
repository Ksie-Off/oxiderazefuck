#include "c_mem.hpp"

#include <mach/mach.h>
#include <mach/mach_vm.h>

bool c_mem::read(uintptr_t address, void* out, size_t size)
{
    if (!address || !out || !size)
        return false;

    mach_vm_size_t read_size = 0;
    kern_return_t result = mach_vm_read_overwrite(mach_task_self(),
                                                  (mach_vm_address_t)address,
                                                  (mach_vm_size_t)size,
                                                  (mach_vm_address_t)(uintptr_t)out,
                                                  &read_size);
    return result == KERN_SUCCESS && read_size == size;
}

bool c_mem::write(uintptr_t address, const void* data, size_t size)
{
    if (!address || !data || !size)
        return false;

    kern_return_t result = mach_vm_write(mach_task_self(),
                                         (mach_vm_address_t)address,
                                         (vm_offset_t)(uintptr_t)data,
                                         (mach_msg_type_number_t)size);
    return result == KERN_SUCCESS;
}

void* c_mem::klass(const void* object)
{
    if (!object)
        return nullptr;

    void* klass_ptr = nullptr;
    if (!read((uintptr_t)object, klass_ptr) || !klass_ptr)
        return nullptr;

    return klass_ptr;
}

std::string c_mem::klass_name_from_klass(void* klass_ptr)
{
    if (!klass_ptr)
        return std::string();

    const char* name = nullptr;
    if (!read((uintptr_t)klass_ptr + 0x10, name) || !name)
        return std::string();

    std::string result;
    result.reserve(32);
    for (int i = 0; i < 96; ++i) {
        char c = 0;
        if (!read((uintptr_t)name + i, c) || !c)
            break;
        result.push_back(c);
    }
    return result;
}

bool c_mem::is_object(const void* object)
{
    uintptr_t address = (uintptr_t)object;
    if (address < 0x100000000ULL)
        return false;

    void* klass_ptr = nullptr;
    if (!read(address, klass_ptr) || !klass_ptr)
        return false;

    uintptr_t klass_address = (uintptr_t)klass_ptr;
    if (klass_address < 0x100000000ULL)
        return false;

    const char* name = nullptr;
    if (!read(klass_address + 0x10, name) || !name)
        return false;

    if ((uintptr_t)name < 0x100000000ULL)
        return false;

    char first = 0;
    if (!read((uintptr_t)name, first) || first == 0)
        return false;

    return true;
}

std::string c_mem::klass_name(const void* object)
{
    return klass_name_from_klass(klass(object));
}

std::string c_mem::read_string(void* il2cpp_string, int max_length)
{
    std::string result;
    if (!is_object(il2cpp_string) || max_length <= 0)
        return result;

    int32_t length = 0;
    if (!read((uintptr_t)il2cpp_string + 0x10, length))
        return result;

    if (length <= 0 || length > max_length)
        return result;

    std::u16string data;
    data.resize((size_t)length);
    if (!read((uintptr_t)il2cpp_string + 0x14, &data[0], (size_t)length * sizeof(char16_t)))
        return result;

    result.reserve((size_t)length);
    for (int32_t i = 0; i < length; ++i) {
        uint32_t c = data[(size_t)i];

        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < length) {
            uint32_t low = data[(size_t)i + 1];
            if (low >= 0xDC00 && low <= 0xDFFF) {
                c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }

        if (c < 0x80) {
            result.push_back((char)c);
        } else if (c < 0x800) {
            result.push_back((char)(0xC0 | (c >> 6)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            result.push_back((char)(0xE0 | (c >> 12)));
            result.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        } else {
            result.push_back((char)(0xF0 | (c >> 18)));
            result.push_back((char)(0x80 | ((c >> 12) & 0x3F)));
            result.push_back((char)(0x80 | ((c >> 6) & 0x3F)));
            result.push_back((char)(0x80 | (c & 0x3F)));
        }
    }

    return result;
}
