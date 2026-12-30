#pragma once

namespace danmakufu {
// What's so hard about a variable-length array, anyway? Just wrap a unique_ptr and forward the usual methods, right?
template <typename T> class VLArray {
public:
  using value_type = T;
  using size_type = std::size_t;
  using difference_type = std::ptrdiff_t;
  using reference = value_type &;
  using const_reference = const value_type &;
  using pointer = value_type *;
  using const_pointer = const value_type *;
  using iterator = pointer;
  using const_iterator = const_pointer;
  using reverse_iterator = std::reverse_iterator<iterator>;
  using const_reverse_iterator = std::reverse_iterator<const_iterator>;

private:
  Box<T[]> mData;
  size_type mSize;

public:
  constexpr VLArray() noexcept : mData(nullptr), mSize(0) {}

  constexpr explicit VLArray(const size_type arraySize)
      : mData(arraySize > 0 ? std::make_unique<T[]>(arraySize) : nullptr), mSize(arraySize) {}

  constexpr VLArray(const size_type arraySize, const T &initialValue)
      : mData(arraySize > 0 ? std::make_unique<T[]>(arraySize) : nullptr), mSize(arraySize) {
    if (mSize > 0) {
      std::fill_n(mData.get(), mSize, initialValue);
    }
  }

  constexpr VLArray(std::initializer_list<T> initList)
      : mData(initList.size() > 0 ? std::make_unique<T[]>(initList.size()) : nullptr), mSize(initList.size()) {
    if (mSize > 0) {
      std::copy(initList.begin(), initList.end(), mData.get());
    }
  }

  constexpr ~VLArray() = default;

  constexpr VLArray(const VLArray &sourceArray)
      : mData(sourceArray.mSize > 0 ? std::make_unique<T[]>(sourceArray.mSize) : nullptr), mSize(sourceArray.mSize) {
    if (mSize > 0) {
      std::copy(sourceArray.begin(), sourceArray.end(), mData.get());
    }
  }

  constexpr VLArray &operator=(const VLArray &sourceArray) {
    if (this != &sourceArray) {
      VLArray tempArray(sourceArray);
      swap(tempArray);
    }
    return *this;
  }

  constexpr VLArray(VLArray &&sourceArray) noexcept
      : mData(std::move(sourceArray.mData)), mSize(std::exchange(sourceArray.mSize, 0)) {}

  constexpr VLArray &operator=(VLArray &&sourceArray) noexcept {
    if (this != &sourceArray) {
      mData = std::move(sourceArray.mData);
      mSize = std::exchange(sourceArray.mSize, 0);
    }
    return *this;
  }

  [[nodiscard]] constexpr iterator begin() noexcept { return mData.get(); }

  [[nodiscard]] constexpr const_iterator begin() const noexcept { return mData.get(); }

  [[nodiscard]] constexpr const_iterator cbegin() const noexcept { return mData.get(); }

  [[nodiscard]] constexpr iterator end() noexcept { return mData.get() + mSize; }

  [[nodiscard]] constexpr const_iterator end() const noexcept { return mData.get() + mSize; }

  [[nodiscard]] constexpr const_iterator cend() const noexcept { return mData.get() + mSize; }

  [[nodiscard]] constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }

  [[nodiscard]] constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }

  [[nodiscard]] constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }

  [[nodiscard]] constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }

  [[nodiscard]] constexpr size_type size() const noexcept { return mSize; }

  [[nodiscard]] constexpr bool empty() const noexcept { return mSize == 0; }

  [[nodiscard]] constexpr size_type max_size() const noexcept { return static_cast<size_type>(-1) / sizeof(T); }

  [[nodiscard]] constexpr reference operator[](size_type targetIndex) { return mData[targetIndex]; }

  [[nodiscard]] constexpr const_reference operator[](size_type targetIndex) const { return mData[targetIndex]; }

  constexpr reference at(size_type targetIndex) {
    if (targetIndex >= mSize) throw std::out_of_range("VariableLengthArray: Index out of bounds");
    return mData[targetIndex];
  }

  constexpr const_reference at(size_type targetIndex) const {
    if (targetIndex >= mSize) throw std::out_of_range("VariableLengthArray: Index out of bounds");
    return mData[targetIndex];
  }

  [[nodiscard]] constexpr reference front() { return mData[0]; }

  [[nodiscard]] constexpr const_reference front() const { return mData[0]; }

  [[nodiscard]] constexpr reference back() { return mData[mSize - 1]; }

  [[nodiscard]] constexpr const_reference back() const { return mData[mSize - 1]; }

  [[nodiscard]] constexpr pointer data() noexcept { return mData.get(); }

  [[nodiscard]] constexpr const_pointer data() const noexcept { return mData.get(); }

  [[nodiscard]] explicit(false) constexpr operator Span<T>() noexcept { return Span<T>(mData.get(), mSize); }

  [[nodiscard]] explicit(false) constexpr operator ReadOnlySpan<T>() const noexcept {
    return ReadOnlySpan<T>(mData.get(), mSize);
  }

  [[nodiscard]] constexpr Span<T> asSpan() noexcept { return Span<T>(mData.get(), mSize); }

  [[nodiscard]] constexpr ReadOnlySpan<T> asReadOnlySpan() const noexcept {
    return ReadOnlySpan<T>(mData.get(), mSize);
  }

  constexpr void swap(VLArray &otherArray) noexcept {
    mData.swap(otherArray.mData);
    std::swap(mSize, otherArray.mSize);
  }

  constexpr void fill(const T &fillValue) { std::fill(begin(), end(), fillValue); }

  constexpr VLArray cloneArray() const { return VariableLengthArray(*this); }
};

// Non-member swap for full STL ADL compliance
template <typename T> constexpr void swap(VLArray<T> &leftArray, VLArray<T> &rightArray) noexcept {
  leftArray.swap(rightArray);
}
} // namespace danmakufu
