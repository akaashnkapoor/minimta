#ifndef MINIMTA_NET_IO_H
#define MINIMTA_NET_IO_H

#include <cstddef>
#include <string>

inline constexpr size_t MAX_LINE = 1000;
inline const std::string CRLF = "\r\n";

bool readLine(int fd, std::string &buffer, std::string &line);
bool sendLine(int fd, std::string message);

#endif