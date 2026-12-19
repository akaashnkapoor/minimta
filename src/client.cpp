#include <iostream>
#include <sys/socket.h>
#include <sys/unistd.h>
#include <sys/types.h>
#include <cstring>
#include <arpa/inet.h>

using namespace std;
#define MYPORT 2525

int main()
{
    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_fd < 0)
    {
        cerr << "Failed to create socket" << endl;
        return 1;
    }

    // Preparing the struct to connect
    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(MYPORT);
    memset(server_addr.sin_zero, '\0', sizeof(server_addr.sin_zero));
    
    int connect_fd = connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
    if (connect_fd)
    {
        cerr << "Connection failed" << endl;
        close(sock_fd);
        return 1;
    }

    // Send the message. 
    string message = "Hello from client!";
    send(sock_fd, message.c_str(), message.size(), 0);

    // Get the reply from the server. 
    char buffer[1024] = {0};
    ssize_t bytes_read = read(sock_fd, buffer, sizeof(buffer)- 1);
    if (bytes_read > 0)
    {
        cout << "Server replied: " << buffer << endl;
    }

    close(sock_fd);
    return 0;
}