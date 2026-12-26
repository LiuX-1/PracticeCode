cpp
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <condition_variable>
#include <cstring>
#include <iostream>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

struct Task {
    int fd;
    uint32_t events;
};

// ==========================================
// 应用层请求队列（生产者：主线程；消费者：worker）
// 注意：这不是内核 epoll 的队列，是额外写代码实现的
// ==========================================
std::mutex q_mtx;
std::condition_variable q_cv;
std::queue<Task> q;
bool g_stop = false;

void push_task(Task t) {
    {
        std::lock_guard<std::mutex> lk(q_mtx);
        q.push(t);
    }
    q_cv.notify_one(); // 唤醒一个阻塞在 cv.wait 的 worker
}

void set_nonblock(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// ==========================================
// 工作线程：阻塞等任务，非阻塞做 I/O
// ==========================================
void worker_loop() {
    while (true) {
        Task task;

        {
            std::unique_lock<std::mutex> lk(q_mtx);

            // 【阻塞】线程同步阻塞：没有任务时线程睡眠，释放 CPU
            // 但这不是 I/O 阻塞，而是条件变量等待
            q_cv.wait(lk, [] { return g_stop || !q.empty(); });

            if (g_stop && q.empty()) return;

            task = q.front();
            q.pop();
        }

        int fd = task.fd;

        if (task.events & EPOLLIN) {
            char buf[4096];

            // 【非阻塞】循环 read 到 EAGAIN，避免阻塞事件循环
            while (true) {
                ssize_t n = read(fd, buf, sizeof(buf));

                if (n > 0) {
                    // 模拟业务处理：解析 HTTP/JSON、转发 vLLM 等
                    const char* resp =
                        "HTTP/1.1 200 OK\r\n"
                        "Content-Length: 2\r\n"
                        "Connection: close\r\n"
                        "\r\n"
                        "ok";

                    // 【非阻塞】write 也可能只写一部分，碰到 EAGAIN 要注册 EPOLLOUT
                    // 这里为简化演示，只写一次
                    ssize_t w = write(fd, resp, strlen(resp));
                    (void)w;

                    close(fd);
                    break;
                } else if (n == 0) {
                    close(fd);
                    break;
                } else {
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        // 【非阻塞关键】当前缓冲区读空了，正常退出
                        break;
                    }
                    close(fd);
                    break;
                }
            }
        }
    }
}

int main() {
    // 1. 创建监听 socket
    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);

    // 【非阻塞】监听 fd 必须非阻塞，accept 才能循环到 EAGAIN
    set_nonblock(listen_fd);

    int opt = 1;
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(8000);

    bind(listen_fd, (sockaddr*)&addr, sizeof(addr));

    // backlog 是全连接队列上限；生产环境不要用 5
    listen(listen_fd, 4096);

    // 2. 创建 epoll
    int epfd = epoll_create1(0);

    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = listen_fd;
    epoll_ctl(epfd, EPOLL_CTL_ADD, listen_fd, &ev);

    // 3. 启动工作线程
    std::vector<std::thread> workers;
    for (int i = 0; i < 4; ++i) {
        workers.emplace_back(worker_loop);
    }

    // 4. 主线程 Reactor 循环
    epoll_event events[64];

    while (true) {
        // 【阻塞】主线程睡眠等“就绪事件”，没事件不占 CPU
        // 这是 I/O 多路复用，不是异步 I/O；通知的是就绪事件
        int n = epoll_wait(epfd, events, 64, -1);

        for (int i = 0; i < n; ++i) {
            int fd = events[i].data.fd;

            if (fd == listen_fd) {
                // 监听 fd 可读：有新连接
                while (true) {
                    // 【非阻塞】没有新连接时立即返回 EAGAIN
                    int cfd = accept4(listen_fd, nullptr, nullptr, SOCK_NONBLOCK);

                    if (cfd < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                        break;
                    }

                    epoll_event cev{};
                    cev.events = EPOLLIN;
                    cev.data.fd = cfd;
                    epoll_ctl(epfd, EPOLL_CTL_ADD, cfd, &cev);
                }
            } else {
                // 已连接 socket 可读：主线程不 read，只入队
                // 这是应用层“异步派发”风格：主线程丢任务后继续 epoll_wait
                push_task({fd, events[i].events});
            }
        }
    }

    return 0;
}