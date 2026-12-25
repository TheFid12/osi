#ifndef LAB6_8_CONTROLLER_H
#define LAB6_8_CONTROLLER_H

#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
#include <sys/types.h>

struct Node {
    pid_t pid;
    int parent_id;
    int left_child;
    int right_child;
};

class Controller {
public:
    explicit Controller(const char* executable);
    ~Controller();
    void run();

private:
    const char* executable_;
    void* context_;
    std::mutex mutex_;
    std::unordered_map<int, Node> nodes_;
    std::vector<int> slots_;
    std::vector<std::thread> requests_;

    void print(const std::string& text);
    bool process_running(Node& node);
    bool build_route(int id, std::vector<int>& route) const;
    bool update_child_link(int parent_id, int child_id, bool add);
    int first_free_slot() const;
    void release_slot(int id);
    void handle_create(std::istringstream& input);
    void handle_remove(std::istringstream& input);
    void handle_exec(std::istringstream& input);
    void handle_ping(std::istringstream& input);
};

#endif
