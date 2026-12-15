#include <vector>
#include <cstddef>
#include <optional>
#include <unordered_map>

class Cache {
  public:
    explicit Cache(size_t ways_, size_t line_count_) : ways_ {
        lines_.
    }

    std::optional<size_t> get_line(size_t index, size_t tag) {
        return lines_
    }

  private:
    std::unordered_map<size_t, std::unordered_map<size_t, size_t>> lines_;
    size_t ways_;
    size_t line_count_;
};