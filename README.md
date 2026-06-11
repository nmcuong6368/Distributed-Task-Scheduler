DistributedScheduler/
├── Shared.h       # Định nghĩa cấu trúc dữ liệu chung (Task, WorkerInfo, PORT)
├── master.cpp     # Mã nguồn quản lý trung tâm, lập lịch và giám sát lỗi
└── worker.cpp     # Mã nguồn nhận tác vụ, tính toán số nguyên tố và gửi heartbeat
Hướng Dẫn Cài Đặt & Biên Dịch
Yêu Cầu Hệ Thống
Hệ điều hành: Linux (Ubuntu/Debian)

Trình biên dịch: GCC/G++ hỗ trợ C++11 trở lên

Thư viện xử lý JSON: nlohmann-json3
