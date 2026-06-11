// master.cpp
#include <iostream>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>
#include <nlohmann/json.hpp>
#include "Shared.h"

using json = nlohmann::json;

std::vector<WorkerInfo> workers;
std::queue<Task> task_queue;
std::vector<Task> all_tasks;

std::mutex mutex_workers;
std::mutex mutex_tasks;

int SCHEDULING_POLICY = 3; 
int rr_index = 0; 

void heartbeat_monitor_thread() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(2));
        
        std::lock_guard<std::mutex> lock_w(mutex_workers);
        time_t now = time(nullptr);
        
        for (auto& w : workers) {
            if (w.alive && (now - w.last_heartbeat > 6)) { 
                std::cout << "[MASTER ALERT] Worker " << w.worker_id << " đã chết (Timeout Heartbeat)!\n";
                w.alive = false;
                close(w.socket_fd);
                
                std::lock_guard<std::mutex> lock_t(mutex_tasks);
                for (auto& t : all_tasks) {
                    if (t.assigned_worker == w.worker_id && t.status == "RUNNING") {
                        t.status = "READY";
                        task_queue.push(t);
                        std::cout << "[RECOVERY] Đã thu hồi Task " << t.task_id << " đưa trở lại hàng đợi.\n";
                    }
                }
            }
        }
    }
}

void scheduler_thread() {
    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        
        std::lock_guard<std::mutex> lock_t(mutex_tasks);
        if (task_queue.empty()) continue;
        
        std::lock_guard<std::mutex> lock_w(mutex_workers);
        int target_idx = -1;
        
        if (SCHEDULING_POLICY == 1 || SCHEDULING_POLICY == 2) {
            size_t checked = 0;
            while (checked < workers.size()) {
                if (workers[rr_index].alive) {
                    target_idx = rr_index;
                    if (SCHEDULING_POLICY == 2) {
                        rr_index = (rr_index + 1) % workers.size();
                    }
                    break;
                }
                rr_index = (rr_index + 1) % workers.size();
                checked++;
            }
        } 
        else if (SCHEDULING_POLICY == 3) {
            int min_load = 99999;
            for (size_t i = 0; i < workers.size(); ++i) {
                if (workers[i].alive && workers[i].current_load < min_load) {
                    min_load = workers[i].current_load;
                    target_idx = i;
                }
            }
        }
        
        if (target_idx != -1) {
            Task t = task_queue.front();
            task_queue.pop();
            
            for (auto& task : all_tasks) {
                if (task.task_id == t.task_id) {
                    task.status = "RUNNING";
                    task.assigned_worker = workers[target_idx].worker_id;
                }
            }
            
            workers[target_idx].current_load++;
            
            json task_json;
            task_json["type"] = "TASK";
            task_json["task_id"] = t.task_id;
            task_json["operation"] = t.task_type;
            task_json["input"] = t.input_data;
            
            std::string msg = task_json.dump() + "\n";
            send(workers[target_idx].socket_fd, msg.c_str(), msg.length(), 0);
            std::cout << "[SCHEDULER] Giao Task " << t.task_id << " (" << t.task_type 
                      << ") cho Worker " << workers[target_idx].worker_id << "\n";
        }
    }
}

void handle_worker_messages(int worker_fd) {
    char buffer[2048];
    while (true) {
        memset(buffer, 0, sizeof(buffer));
        int bytes_recv = recv(worker_fd, buffer, sizeof(buffer) - 1, 0);
        if (bytes_recv <= 0) break;
        
        try {
            json msg = json::parse(std::string(buffer));
            std::string type = msg["type"];
            
            if (type == "HEARTBEAT") {
                int w_id = msg["worker_id"];
                std::lock_guard<std::mutex> lock(mutex_workers);
                for (auto& w : workers) {
                    if (w.worker_id == w_id) {
                        w.last_heartbeat = time(nullptr);
                        w.alive = true;
                    }
                }
            } 
            else if (type == "RESULT") {
                int t_id = msg["task_id"];
                int w_id = msg["worker_id"];
                std::string output = msg["output"];
                
                std::cout << "[MASTER RECEIVE] Task " << t_id << " hoàn thành bởi Worker " << w_id 
                          << ". Kết quả = " << output << "\n";
                
                {
                    std::lock_guard<std::mutex> lock_w(mutex_workers);
                    for (auto& w : workers) {
                        if (w.worker_id == w_id) w.current_load = std::max(0, w.current_load - 1);
                    }
                }
                {
                    std::lock_guard<std::mutex> lock_t(mutex_tasks);
                    for (auto& task : all_tasks) {
                        if (task.task_id == t_id) task.status = "COMPLETED";
                    }
                }
            }
        } catch (...) {
            // Bo qua loi parse chuoi thieu
        }
    }
    close(worker_fd);
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    
    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 10);
    
    std::cout << "[MASTER START] Hệ thống đang mở tại cổng " << PORT << "...\n";
    
    all_tasks.push_back({101, "prime_count", 200000, "READY", -1});
    all_tasks.push_back({102, "prime_count", 500000, "READY", -1});
    all_tasks.push_back({103, "prime_count", 800000, "READY", -1});
    
    for (auto& t : all_tasks) task_queue.push(t);
    
    std::thread(scheduler_thread).detach();
    std::thread(heartbeat_monitor_thread).detach();
    
    int worker_id_generator = 1;
    
    while (true) {
        int client_fd = accept(server_fd, nullptr, nullptr);
        char register_buffer[1024];
        memset(register_buffer, 0, sizeof(register_buffer));
        
        recv(client_fd, register_buffer, sizeof(register_buffer) - 1, 0);
        
        try {
            json reg_msg = json::parse(std::string(register_buffer));
            if (reg_msg["type"] == "REGISTER") {
                int assigned_id = worker_id_generator++;
                
                std::lock_guard<std::mutex> lock(mutex_workers);
                workers.push_back({assigned_id, true, 0, time(nullptr), client_fd});
                std::cout << "[REGISTRATION] Worker " << assigned_id << " đã tham gia mạng lưới.\n";
                
                json ack;
                ack["type"] = "REGISTER_ACK";
                ack["assigned_id"] = assigned_id;
                std::string ack_str = ack.dump() + "\n";
                send(client_fd, ack_str.c_str(), ack_str.length(), 0);
                
                std::thread(handle_worker_messages, client_fd).detach();
            }
        } catch (...) {
            close(client_fd);
        }
    }
    close(server_fd);
    return 0;
}
