// worker.cpp
#include <iostream>
#include <thread>
#include <chrono>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>
#include <cmath>
#include <nlohmann/json.hpp>
#include "Shared.h"

using json = nlohmann::json;

int my_worker_id = -1;
int global_sock_fd = 0;

int compute_prime_counting(int max_val) {
    int count = 0;
    for (int i = 2; i <= max_val; i++) {
        bool is_prime = true;
        for (int j = 2; j <= std::sqrt(i); j++) {
            if (i % j == 0) { is_prime = false; break; }
        }
        if (is_prime) count++;
    }
    return count;
}

void heartbeat_sender_thread() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        if (my_worker_id == -1) continue;
        
        json hb;
        hb["type"] = "HEARTBEAT";
        hb["worker_id"] = my_worker_id;
        
        std::string hb_str = hb.dump() + "\n";
        send(global_sock_fd, hb_str.c_str(), hb_str.length(), 0);
    }
}

int main() {
    global_sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);
    
    if (connect(global_sock_fd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cerr << "[ERROR] Không thể kết nối tới Master Node!\n";
        return -1;
    }
    
    json reg;
    reg["type"] = "REGISTER";
    reg["worker_id"] = 0;
    std::string reg_str = reg.dump() + "\n";
    send(global_sock_fd, reg_str.c_str(), reg_str.length(), 0);
    
    std::thread(heartbeat_sender_thread).detach();
    
    char buffer[2048];
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytes_read = recv(global_sock_fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_read <= 0) {
            std::cout << "[DISCONNECT] Kết nối tới Master bị ngắt.\n";
            break;
        }
        
        try {
            json msg = json::parse(std::string(buffer));
            std::string type = msg["type"];
            
            if (type == "REGISTER_ACK") {
                my_worker_id = msg["assigned_id"];
                std::cout << "[CONNECTED] Được cấp mã hiệu Worker ID = " << my_worker_id << "\n";
            } 
            else if (type == "TASK") {
                int task_id = msg["task_id"];
                std::string op = msg["operation"];
                int input = msg["input"];
                
                std::cout << "[EXECUTION] Đang xử lý Task " << task_id << " (" << op << ") với dữ liệu: " << input << "\n";
                
                std::string result_out = "0";
                if (op == "prime_count") {
                    int count = compute_prime_counting(input);
                    result_out = std::to_string(count);
                }
                
                json res;
                res["type"] = "RESULT";
                res["task_id"] = task_id;
                res["worker_id"] = my_worker_id;
                res["output"] = result_out;
                
                std::string res_str = res.dump() + "\n";
                send(global_sock_fd, res_str.c_str(), res_str.length(), 0);
                std::cout << "[FINISH] Đã hoàn thành tác vụ và gửi kết quả về Master.\n";
            }
        } catch (...) {
            // Bo qua loi chuoi thieu
        }
    }
    close(global_sock_fd);
    return 0;
}
