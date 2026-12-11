#include "smart/tree.hpp"

#include <algorithm>
#include <ranges>

namespace smart {

Node &Node::child(std::string_view name) {
    auto it = std::ranges::find(children_, name, [](const auto &c) { return std::string_view(c->name_); });
    if (it != children_.end()) {
        return **it;
    }
    // make_unique: one allocation, and no leak if push_back throws (the
    // unique_ptr already owns the node). `this` becomes the child's parent.
    children_.push_back(std::make_unique<Node>(std::string(name), this));
    return *children_.back();
}

const Node *Node::find(std::string_view name) const {
    if (name_ == name) {
        return this;
    }
    for (const auto &c : children_) {
        if (const Node *found = c->find(name)) {
            return found;
        }
    }
    return nullptr;
}

std::unique_ptr<Node> Node::detach(std::string_view name) {
    auto it = std::ranges::find(children_, name, [](const auto &c) { return std::string_view(c->name_); });
    if (it == children_.end()) {
        return nullptr;
    }
    std::unique_ptr<Node> out = std::move(*it);  // the vector's slot is now empty...
    children_.erase(it);                         // ...remove it
    out->parent_ = nullptr;                      // a detached subtree is a root
    return out;
}

std::string Node::path() const {
    if (parent_ == nullptr) {
        return name_;
    }
    std::string up = parent_->path();
    return up.ends_with('/') ? up + name_ : up + "/" + name_;
}

std::size_t Node::count() const {
    std::size_t n = 1;
    for (const auto &c : children_) {
        n += c->count();
    }
    return n;
}

std::unique_ptr<Node> build_tree(const std::vector<std::string> &paths) {
    auto root = std::make_unique<Node>("/");
    for (const std::string &p : paths) {
        Node *cur = root.get();  // non-owning: root still owns everything
        for (auto part : p | std::views::split('/')) {
            std::string_view name(part.begin(), part.end());
            if (!name.empty() && name != ".") {
                cur = &cur->child(name);
            }
        }
    }
    return root;
}

namespace {

void render_into(const Node &n, const std::string &prefix, std::string &out) {
    std::vector<const Node *> kids;
    for (const auto &c : n.children()) {
        kids.push_back(c.get());  // .get(): a raw, non-owning view of each child
    }
    std::ranges::sort(kids, {}, &Node::name);
    for (std::size_t i = 0; i < kids.size(); ++i) {
        bool last = i + 1 == kids.size();
        out += prefix + (last ? "└── " : "├── ") + kids[i]->name() + "\n";
        render_into(*kids[i], prefix + (last ? "    " : "│   "), out);
    }
}

} // namespace

std::string render(const Node &root) {
    std::string out = root.name() + "\n";
    render_into(root, "", out);
    return out;
}

} // namespace smart
