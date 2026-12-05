#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include "model/command.h"
#include "model/command_stack.h"

using namespace agentic_cmake::model;
std::vector<std::string> run_log;
int value = 0;

class Add : public Command {
public:
    Add(std::string n, int d) : name_(std::move(n)), d_(d) {}
    void redo() override { value += d_; run_log.push_back("redo " + name_); }
    void undo() override { value -= d_; run_log.push_back("undo " + name_); }
    std::string text() const override { return name_; }
private:
    std::string name_; int d_;
};

int notifications = 0;
void show(CommandStack& s, const char* step) {
    std::cout << step << ": can_undo=" << s.can_undo() << " can_redo=" << s.can_redo()
              << " undo_text='" << s.undo_text() << "' redo_text='" << s.redo_text()
              << "' value=" << value << " notifications=" << notifications << "\n";
}

int main() {
    CommandStack s;
    s.add_listener([] { ++notifications; });
    show(s, "empty");
    s.undo(); show(s, "undo on empty");
    s.redo(); show(s, "redo on empty");
    s.push(std::make_unique<Add>("Add one", 1)); show(s, "push A");
    s.push(std::make_unique<Add>("Add ten", 10)); show(s, "push B");
    s.push(std::make_unique<Add>("Add hundred", 100)); show(s, "push C");
    s.undo(); show(s, "undo");
    s.undo(); show(s, "undo");
    s.redo(); show(s, "redo");
    std::cout << "A1 run_log:"; for (auto& l : run_log) std::cout << " [" << l << "]"; std::cout << "\n";
    s.push(std::make_unique<Add>("Add thousand", 1000)); show(s, "push D");
    s.redo(); show(s, "redo after push (nothing)");
    // undo all, then redo should go D, not C
    s.undo(); s.undo(); s.undo(); show(s, "undo x3");
    s.undo(); show(s, "undo on bottom");
    s.redo(); s.redo(); s.redo(); show(s, "redo x3");
    s.redo(); show(s, "redo on top");
    // two commands with same text: undo_text same after undo -> listener counts
    s.push(std::make_unique<Add>("Same", 1)); s.push(std::make_unique<Add>("Same", 1)); show(s, "push Same x2");
    s.clear(); show(s, "clear");
    s.clear(); show(s, "clear again");
    std::cout << "full run_log:"; for (auto& l : run_log) std::cout << " [" << l << "]"; std::cout << "\n";
    // second listener
    CommandStack t; int a=0,b=0; t.add_listener([&]{++a;}); t.add_listener([&]{++b;});
    t.push(std::make_unique<Add>("X",0)); std::cout << "two listeners after push: " << a << " " << b << "\n";
}
