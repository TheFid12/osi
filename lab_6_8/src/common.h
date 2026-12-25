#ifndef LAB6_8_COMMON_H
#define LAB6_8_COMMON_H
#include <string>

void trim(std::string& text);
bool parse_int(const std::string& text, int& value);
std::string node_endpoint(int id);
std::string node_socket_path(int id);
bool request_node(void* context, int id, const std::string& request,
                  std::string& reply, int timeout_ms);

#endif
