// Shared.h
#pragma once
#include <string>
#include <ctime>

// Định nghĩa cổng kết nối mặc định
#define PORT 8080

// Cấu trúc WorkerInfo theo yêu cầu tài liệu (thêm socket_fd để quản lý kết nối)
struct WorkerInfo {
    int worker_id;          // [cite: 176]
    bool alive;             // [cite: 177]
    int current_load;       // [cite: 178]
    time_t last_heartbeat;  // [cite: 179]
    int socket_fd;          // Socket để gửi/nhận dữ liệu với worker này
};

// Cấu trúc Task quản lý trạng thái
struct Task {
    int task_id;            // [cite: 183]
    std::string task_type;  // factorial, prime_count, matrix_mult, ... [cite: 68]
    int input_data;         // Dữ liệu đầu vào [cite: 69]
    std::string status;     // "READY", "RUNNING", "COMPLETED" [cite: 184, 185, 187, 188]
    int assigned_worker;    // [cite: 189]
};
