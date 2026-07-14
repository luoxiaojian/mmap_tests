#include <string>
#include <atomic>
#include <thread>
#include <iostream>
#include <vector>
#include <algorithm>
#include <random>

#include <fcntl.h>
#include <unistd.h>

#include "utils.h"

template<typename T>
void PODBenchmark(int fd, int thread_num, size_t elem_num, size_t count) {
    std::vector<std::thread> threads;
    std::atomic<size_t> offset(0);
    std::atomic<uint64_t> ret(0);

    double start = get_current_time();
    for (int i = 0; i < thread_num; ++i) {
        threads.emplace_back([&]() {
            uint64_t local_ret = 0;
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
                T val;
                while (cur_begin != cur_end) {
                    pread(fd, &val, sizeof(T), dis(gen) * sizeof(T));
                    local_ret += val;
                    ++cur_begin;
                }
            }
            ret += local_ret;
        });
    }
    for (auto &thrd: threads) {
        thrd.join();
    }
    double end = get_current_time();

    std::cout << "elapsed: " << end - start << ", " << ret.load() << std::endl;
    std::cout << "access per second: " << static_cast<double>(count) / (end - start) << std::endl;
}

int main(int argc, char **argv) {
    std::string filename = argv[1];
    int thread_num = atoi(argv[2]);
    size_t count = atoi(argv[3]);
    size_t window_size = argc > 4 ? atoll(argv[4]) : std::numeric_limits<size_t>::max();
    int unit_size = argc > 5 ? atoi(argv[5]) : 1;

    size_t fs = file_size(filename);
    size_t elem_num = std::min(fs, window_size) / (sizeof(uint8_t) * unit_size);

    std::cout << "==============================================================" << std::endl;
    std::cout << "start pread rnd test: " << std::endl;
    std::cout << "\tthread_num = " << thread_num << std::endl;
    std::cout << "\tcount = " << count << std::endl;
    std::cout << "\twindow_size = " << std::min(window_size, fs) << std::endl;
    std::cout << "\tunit_size = " << unit_size << std::endl;

    int fd = open(filename.c_str(), O_RDONLY);

    if (unit_size == 1) {
        PODBenchmark<uint8_t>(fd, thread_num, elem_num, count);
    } else if (unit_size == 2) {
        PODBenchmark<uint16_t>(fd, thread_num, elem_num, count);
    } else if (unit_size == 4) {
        PODBenchmark<uint32_t>(fd, thread_num, elem_num, count);
    } else if (unit_size == 8) {
        PODBenchmark<uint64_t>(fd, thread_num, elem_num, count);
    } else {
        std::cout << "unsupported unit size: " << unit_size << std::endl;
    }

    return 0;
}
