#pragma once
#include "danmakufu/assets/AssetManager.hpp"
#include "danmakufu/debug_ui/ImGuiLogWindow.hpp"

namespace danmakufu {
//****************************************************************************
// AssetColumn<T>
//	One column of an AssetInfoPanel<T> table. `text` formats a cell; `order`, if set,
//	compares two assets directly on the underlying value (so e.g. a "Size" column sorts
//	numerically, not on the formatted string) - leave it null for an unsortable column.
//****************************************************************************
template <class T> struct AssetColumn {
  Str header;
  float width = 0.f; // 0 = auto
  bool stretch = true;
  bool defaultSort = false;
  bool tooltip = false;
  std::function<String(const Rc<T> &)> text;
  std::function<std::strong_ordering(const Rc<T> &, const Rc<T> &)> order;
};

//****************************************************************************
// AssetInfoPanel<T>
//	Generic ImGui debug table over one AssetManager<T>'s cache. Replaces what used to be
//	a hand-copied ~120-line XxxDisplay/Column/compare/processGui block per asset type
//	(TextureManager::InfoPanel, ShaderManager::InfoPanel, AudioManager::InfoPanel) - each
//	manager now just supplies its column list (see e.g. TextureManager::infoColumns()).
//
//	update() takes a fresh snapshot() every frame and re-sorts it under the last-known
//	sort spec, so newly loaded/unloaded assets show up correctly sorted immediately.
//	processGui() owns a small copy of ImGui's current sort spec (column index + direction)
//	rather than holding onto the ImGuiTableSortSpecs pointer itself across frames, which
//	is only valid for the call that produced it.
//****************************************************************************
template <class T> class AssetInfoPanel final : public LogPanel {
  struct Row {
    void *address;
    Vec<String> cells;
  };

  struct SortKey {
    int column;
    ImGuiSortDirection direction;
  };

  AssetManager<T> &mManager;
  Vec<AssetColumn<T>> mColumns;
  Vec<Row> mRows;
  Vec<SortKey> mSortSpec;

  bool assetLess(const Rc<T> &a, const Rc<T> &b) const {
    for (const SortKey &key : mSortSpec) {
      if (key.column < 0 || key.column >= static_cast<int>(mColumns.size())) continue;
      const auto &order = mColumns[key.column].order;
      if (!order) continue;

      if (const std::strong_ordering cmp = order(a, b); cmp != 0) {
        return key.direction == ImGuiSortDirection_Ascending ? cmp < 0 : cmp > 0;
      }
    }
    return a.get() < b.get(); // stable fallback
  }

  void resort() {
    Vec<Rc<T>> assets = mManager.snapshot();
    if (!mSortSpec.empty() && assets.size() > 1) {
      ranges::sort(assets, [this](const Rc<T> &a, const Rc<T> &b) { return assetLess(a, b); });
    }

    mRows.clear();
    mRows.reserve(assets.size());
    for (const Rc<T> &asset : assets) {
      Row row{.address = asset.get()};
      row.cells.reserve(mColumns.size());
      for (const AssetColumn<T> &col : mColumns)
        row.cells.push_back(col.text(asset));
      mRows.push_back(MOVE(row));
    }
  }

public:
  AssetInfoPanel(String name, AssetManager<T> &manager, Vec<AssetColumn<T>> columns)
      : LogPanel{name, name}, mManager{manager}, mColumns{MOVE(columns)} {}

  void update() override { resort(); }

  void processGui() override {
    if (const float ht = ImGui::GetContentRegionAvail().y - 32;
        ImGui::BeginChild((name() + "_child_table").c_str(), ImVec2(0, ht), 0, ImGuiWindowFlags_HorizontalScrollbar)) {
      constexpr ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable |
                                        ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY |
                                        ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_RowBg |
                                        ImGuiTableFlags_Sortable;

      if (ImGui::BeginTable((name() + "_table").c_str(), static_cast<int>(mColumns.size()), flags)) {
        ImGui::TableSetupScrollFreeze(0, 1);

        for (int i = 0; i < static_cast<int>(mColumns.size()); ++i) {
          const AssetColumn<T> &col = mColumns[i];
          ImGuiTableColumnFlags colFlags = col.stretch ? ImGuiTableColumnFlags_WidthStretch
                                                       : ImGuiTableColumnFlags_WidthFixed;
          if (col.defaultSort) colFlags |= ImGuiTableColumnFlags_DefaultSort;
          if (!col.order) colFlags |= ImGuiTableColumnFlags_NoSort;
          ImGui::TableSetupColumn(col.header.data(), colFlags, col.width, i);
        }

        ImGui::TableHeadersRow();

        if (ImGuiTableSortSpecs *specs = ImGui::TableGetSortSpecs()) {
          if (specs->SpecsDirty) {
            mSortSpec.clear();
            for (const auto &spec : Span{specs->Specs, static_cast<usize>(specs->SpecsCount)}) {
              mSortSpec.push_back({static_cast<int>(spec.ColumnUserID), spec.SortDirection});
            }
            resort();
            specs->SpecsDirty = false;
          }
        }

        ImGui::PushFont(nullptr, 15);

        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(mRows.size()));
        while (clipper.Step()) {
          for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
            const Row &row = mRows[i];
            ImGui::TableNextRow();
            for (int c = 0; c < static_cast<int>(mColumns.size()); ++c) {
              ImGui::TableSetColumnIndex(c);
              ImGui::TextUnformatted(row.cells[c].c_str());
              if (mColumns[c].tooltip && ImGui::IsItemHovered()) ImGui::SetTooltip("%s", row.cells[c].c_str());
            }
          }
        }

        ImGui::PopFont();
        ImGui::EndTable();
      }
    }
    ImGui::EndChild();

    ImGui::Dummy(ImVec2(0, 4));
    ImGui::Indent(6);
  }
};
} // namespace danmakufu
