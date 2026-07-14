#include <string>
#include <atomic>
#include <thread>
#include <iostream>
#include <vector>
#include <algorithm>
#include <random>

#include <sys/mman.h>
#include <fcntl.h>

#include "utils.h"

template<int length>
void benchmark(void *data, size_t size, int thread_num, size_t count) {
    std::vector<std::thread> threads;
    std::atomic<size_t> offset(0);

    Binary<length> *data_ptr = reinterpret_cast<Binary<length> *>(data);
    size_t elem_num = size / sizeof(Binary<length>);

    std::vector<Binary<length>> data_vec(thread_num);

    double start = get_current_time();
    for (int i = 0; i < thread_num; ++i) {
        threads.emplace_back([&](int tid) {
            Binary<length> local_ret;
            for (int k = 0; k < length; ++k) {
                local_ret.data[k] = 0;
            }
            const size_t iter_count = 32 * 1024;
            std::random_device rd;
            std::mt19937 gen(rd());
            std::uniform_int_distribution<uint64_t> dis(0, elem_num);
            while (true) {
                size_t cur_begin = std::min(offset.fetch_add(iter_count), count);
                size_t cur_end = std::min(cur_begin + iter_count, count);
                if (cur_begin == cur_end) {
                    break;
                }
                while (cur_begin != cur_end) {
                    local_ret += data_ptr[dis(gen)];
                    ++cur_begin;
                }
            }
            data_vec[tid] = local_ret;
        }, i);
    }
    for (auto &thrd: threads) {
        thrd.join();
    }
    double end = get_current_time();

    Binary<length> ret;
    for (int k = 0; k < length; ++k) {
        ret.data[k] = 0;
    }
    for (int k = 0; k < thread_num; ++k) {
        ret += data_vec[k];
    }

    std::cout << "elapsed: " << end - start << ", " << ret << std::endl;
    std::cout << "access per second: " << static_cast<double>(count) / (end - start) << std::endl;
}

int main(int argc, char **argv) {
    std::string filename = argv[1];
    int thread_num = atoi(argv[2]);
    int hint = atoi(argv[3]);
    size_t count = atoi(argv[4]);
    size_t window_size = argc > 5 ? atoll(argv[5]) : std::numeric_limits<size_t>::max();
    int unit_size = argc > 6 ? atoi(argv[6]) : 1;

    size_t fs = file_size(filename);
    size_t elem_num = std::min(fs, window_size) / sizeof(uint8_t);

    std::cout << "==============================================================" << std::endl;
    std::cout << "start mmap rnd test: " << std::endl;
    std::cout << "\tthread_num = " << thread_num << std::endl;
    std::cout << (hint == 1 ? "\trandom hint" : (hint == 2 ? "\tsequential hint" : "\tnormal hint")) << std::endl;
    std::cout << "\tcount = " << count << std::endl;
    std::cout << "\twindow_size = " << std::min(window_size, fs) << std::endl;

    int fd = open(filename.c_str(), O_RDONLY);
    uint8_t *data = (uint8_t *) mmap(NULL, fs, PROT_READ, MAP_SHARED, fd, 0);
    if (hint == 1) {
        madvise(data, fs, MADV_RANDOM);
    } else if (hint == 2) {
        madvise(data, fs, MADV_SEQUENTIAL);
    } else {
        madvise(data, fs, MADV_NORMAL);
    }

    warmup(data, elem_num, 1);

    if (unit_size == 1) {
        benchmark<1>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 2) {
        benchmark<2>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 4) {
        benchmark<4>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 8) {
        benchmark<8>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 16) {
        benchmark<16>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 32) {
        benchmark<32>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 64) {
        benchmark<64>(data, std::min(window_size, fs), thread_num, count);
    } else if (unit_size == 128) {
        benchmark<128>(data, std::min(window_size, fs), thread_num, count);
    } else {
        std::cout << "unsupported unit size: " << unit_size << std::endl;
    }

    return 0;
}
