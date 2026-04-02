#pragma once
#include <cstdint>
#include <cstddef>
#include <intrin.h>

//
// These values have almost certainly changed.
// You will need to get new decrypts.
//

//
// Decrypt a string in-place. Key = (index % 56) + 53.
//
inline void decrypt_string(char* buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        buf[i] ^= static_cast<char>((i % 56) + 53);
    }
}

//
// Decrypt entity manager pointer
// ROL(value + 0x77FF4DDF516EED3F, 36) - 89
//
inline uint64_t decrypt_entity_manager(uint64_t encrypted) {
    return _rotl64(encrypted + 0x77FF4DDF516EED3FULL, 36) - 89;
}

//
// Decrypt camera manager
// (ROL(value, 11) ^ 0xBE733C59AB105A9F) - 0x7469A87D6DE958A8
//
inline uint64_t decrypt_camera_manager(uint64_t encrypted) {
    return (_rotl64(encrypted, 11) ^ 0xBE733C59AB105A9FULL) - 0x7469A87D6DE958A8ULL;
}

//
// Decrypt game state
// ROL(value - 100, 47) ^ 0x678986F9FD521FF9
//
inline uint64_t decrypt_game_state(uint64_t encrypted) {
    return _rotl64(encrypted - 100, 47) ^ 0x678986F9FD521FF9ULL;
}

//
// Decrypt entity list count/base
// ROR((value ^ 0xA4B142E68329A1B8) - 0x3C6D1896C18C7E52, 10) & 0x3FFFFFFF
//
inline uint64_t decrypt_entity_count(uint64_t encrypted) {
    uint64_t v = (encrypted ^ 0xA4B142E68329A1B8ULL) - 0x3C6D1896C18C7E52ULL;
    return _rotr64(v, 10) & 0x3FFFFFFF;
}

//
// Decrypt entity bone component pointer (entity + 72)
// ROL(ROL(value, 56) + 0x24118AA86E8F1338, 12)
//
inline uint64_t decrypt_bone_component(uint64_t encrypted) {
    return _rotl64(_rotl64(encrypted, 56) + 0x24118AA86E8F1338ULL, 12);
}
