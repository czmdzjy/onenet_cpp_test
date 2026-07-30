#ifndef BASE64_H
#define BASE64_H

#include <string>
#include <vector>

std::string base64_encode(const std::vector<uint8_t>& data);

std::vector<uint8_t> base64_decode(const std::string& encoded);

#endif
