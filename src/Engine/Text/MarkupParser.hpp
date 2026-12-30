#pragma once

#include <ctre.hpp>

namespace danmakufu {
enum class NodeType : u8 { Text, Tag };

struct MarkupNode {
  NodeType type;

  // Tag data
  String tagName;
  Option<String> tagValue;               // The primary value (e.g., [color=red])
  HashMap<String, Option<String>> parameters; // Extended params (e.g., size=10 or clear)

  // Text data
  String textContent;
};

class MarkupParser {
public:
  // Returns a flat list of sequence tokens
  static Vec<Box<MarkupNode>> parse(Str input) {
    Vec<Box<MarkupNode>> nodes;
    size_t pos = 0;

    auto appendText = [&](const Str text) {
      if (text.empty()) return;
      // Merge adjacent text nodes
      if (!nodes.empty() && nodes.back()->type == NodeType::Text) {
        nodes.back()->textContent += text;
      } else {
        auto textNode = std::make_unique<MarkupNode>();
        textNode->type = NodeType::Text;
        textNode->textContent = String(text);
        nodes.push_back(std::move(textNode));
      }
    };

    while (pos < input.size()) {
      const size_t bracketOpen = input.find('[', pos);
      if (bracketOpen == Str::npos) {
        appendText(input.substr(pos));
        break;
      }

      if (bracketOpen > pos) {
        appendText(input.substr(pos, bracketOpen - pos));
      }

      const size_t bracketClose = input.find(']', bracketOpen);
      if (bracketClose == Str::npos) {
        // Malformed/Unclosed bracket, treat rest as text
        appendText(input.substr(bracketOpen));
        break;
      }

      const Str tagContent = input.substr(bracketOpen + 1, bracketClose - bracketOpen - 1);
      pos = bracketClose + 1;

      auto newNode = parseTag(tagContent);
      nodes.push_back(std::move(newNode));
    }

    return nodes;
  }

private:
  static Box<MarkupNode> parseTag(Str content) {
    auto node = std::make_unique<MarkupNode>();
    node->type = NodeType::Tag;
    bool isFirst = true;

    for (constexpr auto pattern =
           ctll::fixed_string{"([a-zA-Z0-9_\\-]+)\\s*(?:=\\s*(?:\"([^\"]*)\"|'([^']*)'|([^\\s]+)))?"};
         auto match : ctre::search_all<pattern>(content)) {
      String key = match.get<1>().to_string();
      Option<String> value = std::nullopt;

      if (match.get<2>())
        value = match.get<2>().to_string();
      else if (match.get<3>())
        value = match.get<3>().to_string();
      else if (match.get<4>())
        value = match.get<4>().to_string();

      if (isFirst) {
        node->tagName = key;
        node->tagValue = value;
        isFirst = false;
      } else {
        node->parameters.insert_or_assign(key, value);
      }
    }

    if (isFirst) node->tagName = "unknown";
    return node;
  }
};
} // namespace danmakufu
