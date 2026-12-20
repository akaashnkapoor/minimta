
#include "net_io.h"

#include <cerrno>
#include <cstring>
#include <iostream>
#include <string_view>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

bool readLine(int fd, std::string &buffer, std::string &line)
{
	// First find the delimiter
	size_t pos = buffer.find(CRLF);
	while(pos == std::string::npos)
	{
		char tmp_buffer[MAX_LINE];
		ssize_t bytes_read = read(fd, tmp_buffer, sizeof(tmp_buffer));
		if (bytes_read == 0) 
		{
			std::cout << "Client closed the connection. " << std::endl;
			return false;
		}
		else if (bytes_read < 0)
		{
			std::cerr << "Error on client end " << strerror(errno) << std::endl;
			return false;
		}
		else
		{
			buffer.append(tmp_buffer, bytes_read);
		}

		// Find the delimiter now that the buffer has been filled up
		pos = buffer.find(CRLF);
		
		if((pos == std::string::npos) && (buffer.size() > MAX_LINE))
		{
			std::cout << "Max buffer reach no delimiter" << std::endl;
			return false;
		} 
	}

	if(pos + CRLF.size() > MAX_LINE)
	{
		std::cout << "The line is too long. Disconnecting" << std::endl;
		return false;
	}
	line = buffer.substr(0, pos);
	buffer.erase(0, pos + CRLF.size());
	return true;
}

bool sendLine(int fd, std::string message)
{
	//Append the message first. Then use string view to
	//keep track of bytes sent. 
	message.append(CRLF);
	std::string_view data = message;
	size_t total_sent = 0;
	while(total_sent < data.size())
	{
		ssize_t sent = send(
			fd,
			data.data() + total_sent,
			data.size() - total_sent,
			0
		);
		if (sent < 0)
		{
			if (errno == EINTR)
			{
				continue;
			}
			if (errno == EPIPE || errno == ECONNRESET)
			{
				std::cerr << "The Client has disconnected: " << strerror(errno) << std::endl;
				return false;
			}
			std::cerr << "Send failed: " << strerror(errno) << std::endl;
			return false;
		}
		total_sent += (size_t)(sent);
	}
	
	return true;
}
