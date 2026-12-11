// A tree of path components. Each node OWNS its children (std::unique_ptr), and
// OBSERVES its parent (a plain, non-owning pointer): the parent always outlives
// its children, so the pointer can never dangle.
#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace smart {

class Node {
public:
    explicit Node(std::string name, Node *parent = nullptr) : name_(std::move(name)), parent_(parent) { ++live_; }

    Node(const Node &) = delete;  // copying a tree would need a deep copy: not provided
    Node &operator=(const Node &) = delete;

    // Returns the child called `name`, creating it if needed.
    Node &child(std::string_view name);
    const Node *find(std::string_view name) const;  // depth-first search; nullptr if absent

    // Removes and returns a child subtree: ownership moves to the caller.
    std::unique_ptr<Node> detach(std::string_view name);

    std::string path() const;  // walks up the parent pointers
    std::size_t count() const; // this node and all its descendants
    const std::string &name() const { return name_; }
    const Node *parent() const { return parent_; }
    const std::vector<std::unique_ptr<Node>> &children() const { return children_; }

    static long live() { return live_; }  // for the tests: all nodes are freed
    ~Node() { --live_; }

private:
    std::string name_;
    Node *parent_;
    std::vector<std::unique_ptr<Node>> children_;
    inline static long live_ = 0;
};

// Builds a tree from slash-separated paths ("a/b/c"). The root is called "/".
std::unique_ptr<Node> build_tree(const std::vector<std::string> &paths);

// Prints the tree with box-drawing characters, children sorted by name.
std::string render(const Node &root);

} // namespace smart
