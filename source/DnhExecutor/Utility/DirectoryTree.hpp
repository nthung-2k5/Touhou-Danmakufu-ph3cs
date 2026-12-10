#pragma once

#include <concepts>
class DirectoryTree {
public:
  struct Node;

  struct Node {
    HashMap<String, Box<Node>> children;
    bool isTerminal{false}; // True if this exact path was explicitly inserted
  };

private:
  Box<Node> mRoot;

  // Zero-allocation path tokenizer
  [[nodiscard]] static Vec<Str> splitPath(Str path) {
    Vec<Str> components;
    size_t start = 0;
    while ((start = path.find_first_not_of('/', start)) != Str::npos) {
      const size_t end = path.find('/', start);
      components.push_back(path.substr(start, end - start));
      start = end;
    }
    return components;
  }

  // Helper to traverse to a specific node based on a path
  [[nodiscard]] const Node *findNode(const Str path) const noexcept {
    const Node *current = mRoot.get();
    for (Str component : splitPath(path)) {
      auto it = current->children.find(component);
      if (it == current->children.end()) {
        return nullptr;
      }
      current = it->second.get();
    }
    return current;
  }

public:
  DirectoryTree() : mRoot(std::make_unique<Node>()) {}

  void clear() { mRoot = std::make_unique<Node>(); }

  void insert(const Str path) {
    Node *current = mRoot.get();
    for (Str component : splitPath(path)) {
      auto it = current->children.find(component);
      if (it == current->children.end()) {
        // Only allocate String when a new directory node is actually created
        it = current->children.emplace(String(component), std::make_unique<Node>()).first;
      }
      current = it->second.get();
    }
    current->isTerminal = true;
  }

  template <ranges::input_range R>
    requires std::convertible_to<ranges::range_value_t<R>, Str>
  void insertAll(R &&paths) {
    // By reference: a range of std::string temporaries (FileManager's) would leave a Str copy viewing a destroyed string.
    for (auto &&path : paths) {
      insert(Str(path));
    }
  }

  // A directory exists only if it has at least one child (file or subdirectory) inside it
  [[nodiscard]] bool isDirectory(const Str path) const noexcept {
    const Node *node = findNode(path);
    return node != nullptr && !node->children.empty();
  }

  // A file exists if the path is valid AND it was explicitly inserted as a terminal endpoint
  [[nodiscard]] bool isFile(const Str path) const noexcept {
    const Node *node = findNode(path);
    return node != nullptr && node->isTerminal;
  }

  [[nodiscard]] Vec<String> children(const Str path, const bool recursive = false) const {
    const Node *node = findNode(path);
    if (!node) return {};

    Vec<String> result;

    if (recursive) {
      // C++23 "Deducing This" (this auto&) allows a lambda to call itself cleanly
      auto dfs = [&](this auto &self, const Node *curr, const String &currentPath) -> void {
        for (const auto &[name, childNode] : curr->children) {
          String childPath = currentPath.empty() ? name : currentPath + "/" + name;
          result.push_back(childPath);
          self(childNode.get(), childPath); // Recursive call
        }
      };
      dfs(node, "");
    } else {
      // Non-recursive: just grab immediate children
      result.reserve(node->children.size());
      for (const auto &name : node->children | views::keys) {
        result.push_back(name);
      }
    }

    return result;
  }
};