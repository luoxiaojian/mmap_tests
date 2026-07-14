#ifndef MMAP_TESTS_UTILS_H
#define MMAP_TESTS_UTILS_H

#include <iostream>
#include <string>

#include <sys/time.h>

inline size_t file_size(const std::string& filename) {
  FILE* fin = fopen(filename.c_str(), "rb");
  fseek(fin, 0, SEEK_END);
  size_t size = ftell(fin);
  fclose(fin);
  return size;
}

inline double get_current_time() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  return tv.tv_sec + tv.tv_usec * 1e-6;
}

inline void warmup(uint8_t* data, size_t size, int stride) {
  uint64_t sum = 0;
  double start = get_current_time();
  for (size_t i = 0; i < size; i += stride) {
    sum += data[i];
  }
  double end = get_current_time();
  std::cout << "warmup: " << end - start << ", " << sum << std::endl;
}

template <int length>
class Binary {
 public:
  Binary() = default;

  ~Binary() = default;

  Binary& operator+=(const Binary& rhs);

  std::array<uint8_t, length> data;
};

template <int length, int loc>
struct BinaryImpl {
  static void add(Binary<length>& lhs, const Binary<length>& rhs) {
    lhs.data[loc] += rhs.data[loc];
    BinaryImpl<length, loc - 1>::add(lhs, rhs);
  }
};

template <int length>
struct BinaryImpl<length, 0> {
  static void add(Binary<length>& lhs, const Binary<length>& rhs) {
    lhs.data[0] += rhs.data[0];
  }
};

template <int length>
Binary<length>& Binary<length>::operator+=(const Binary<length>& rhs) {
  BinaryImpl<length, length - 1>::add(*this, rhs);
  return *this;
}

namespace std {

template <int length>
ostream& operator<<(ostream& os, const ::Binary<length>& binary) {
  os << "[";
  for (int i = 0; i < length - 1; ++i) {
    os << static_cast<int>(binary.data[i]) << ", ";
  }
  if (length > 0) {
    os << static_cast<int>(binary.data[length - 1]);
  }
  os << "]";
  return os;
}

}  // namespace std

template <int length>
class MMapAccessor {
 public:
  MMapAccessor(const std::string& filename, int hint = 0) {
    size_ = file_size(filename);
    int fd = open(filename.c_str(), O_RDONLY);
    data_ = (uint8_t*) mmap(NULL, size, PROT_READ, MAP_SHARED, fd, 0);
    if (hint == 1) {
      madvise(data_, size, MADV_RANDOM);
    } else if (hint == 2) {
      madvise(data_, size, MADV_SEQUENTIAL);
    } else {
      madvise(data_, size, MADV_NORMAL);
    }
  }

  ~MMapAccessor() { munmap(data_, size_); }

  void Accumulate(Binary<length>& ret, size_t index) {
    ret += *reinterpret_cast<Binary<length>*>(data_ + index * length);
  }

 private:
  uint8_t* data_;
  size_t size_;
};

template <int length>
class PReadAccessor {
 public:
  PReadAccessor(const std::string& filename) {
    size_ = file_size(filename);
    fd_ = open(filename.c_str(), O_RDONLY);
  }

  ~PReadAccessor() { close(fd_); }

  void Accumulate(Binary<length>& ret, size_t index) {
    Binary<length> cur;
    pread(fd_, &cur, length, index * length);
    ret += cur;
  }

 private:
  int fd_;
  size_t size_;
};

#endif  // MMAP_TESTS_UTILS_H
