#include <atomic>
#include <csignal>
#include <iostream>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>
#include <arpa/inet.h>
#include <cerrno>
#include <string>
#include <string_view>
#include <vector>

using namespace std;

#define MYPORT 2525
constexpr size_t MAX_LINE = 1000;
const string CRLF = "\r\n";

enum class State{
	CONNECTED,
	GREETED,
	MAIL,
	RCPT,
	DATA
};

enum class Command{
	Ehlo,
	Helo,
	Noop,
	Quit,
	Rset,
	Mail,
	Rcpt,
	Data,
	Unknown
};

struct Session {
	State state = State::CONNECTED;
	string sender;
	vector<string> recipients;
	string message;
	bool quit = false;
};


Command parseCommand(const string& verb)
{
	if(verb == "EHLO") return Command::Ehlo;
	if(verb == "HELO") return Command::Helo;
	if(verb == "NOOP") return Command::Noop;
	if(verb == "QUIT") return Command::Quit;
	if(verb == "RSET") return Command::Rset;
	if(verb == "MAIL") return Command::Mail;
	if(verb == "RCPT") return Command::Rcpt;
	if(verb == "DATA") return Command::Data;
	return Command::Unknown;
}


string handleCommand(Session &s, const string& line)
{
	string verb;
	string args;
	
	if(line.find('\0') != string::npos)
	{
		return "500 Command not recognized";
	}

	//Finds if single/double verb command
	size_t pos = line.find(' ');
	if( pos != string::npos)
	{
		verb = line.substr(0,pos);
		args = line.substr(pos+1);
	}
	else
	{
		verb = line;
	}

	//Converts command to uppercase
	for(char &c : verb)
	{
		c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
	}

	//Return the appropriate output to send. 
	switch(parseCommand(verb))
	{
		case(Command::Ehlo):
		case(Command::Helo):
			if(args.empty()) return "501 Syntax error in parameters or arguments";
			s.state = State::GREETED;
			return "250 minimta";
		case(Command::Noop):
			return "250 ok";
		case(Command::Quit):
			s.quit = true;
			return "221 bye";
		case(Command::Rcpt):
		case(Command::Mail):
		case(Command::Data):
		case(Command::Rset):
			return "502 Command not implemented";
		case(Command::Unknown):
			return "500 Command not recognized";
	}

	return "451 Internal Error";
}

atomic<bool> keep_running{true};
void handle_signal(int)
{
	keep_running = false;
}

bool readLine(int fd, string &buffer, string &line)
{
	// First find the delimiter
	size_t pos = buffer.find(CRLF);
	while(pos == string::npos)
	{
		char tmp_buffer[MAX_LINE];
		ssize_t bytes_read = read(fd, tmp_buffer, sizeof(tmp_buffer));
		if (bytes_read == 0) 
		{
			cout << "Client closed the connection. " << endl;
			return false;
		}
		else if (bytes_read < 0)
		{
			cerr << "Error on client end " << strerror(errno) << endl;
			return false;
		}
		else
		{
			buffer.append(tmp_buffer, bytes_read);
		}

		// Find the delimiter now that the buffer has been filled up
		pos = buffer.find(CRLF);
		
		if((pos == string::npos) && (buffer.size() > MAX_LINE))
		{
			cout << "Max buffer reach no delimiter" << endl;
			return false;
		} 
	}

	if(pos + CRLF.size() > MAX_LINE)
	{
		cout << "The line is too long. Disconnecting" << endl;
		return false;
	}
	line = buffer.substr(0, pos);
	buffer.erase(0, pos + CRLF.size());
	return true;
}

bool sendLine(int fd, string message)
{
	//Append the message first. Then use string view to
	//keep track of bytes sent. 
	message.append(CRLF);
	string_view data = message;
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
				cerr << "The Client has disconnected: " << strerror(errno) << endl;
				return false;
			}
			cerr << "Send failed: " << strerror(errno) << endl;
			return false;
		}
		total_sent += (size_t)(sent);
	}
	
	return true;
}

int main()
{
	// Signal handling for knowing when to Ctrl+C.
	struct sigaction sa{};
	sa.sa_handler = handle_signal;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = 0;
	sigaction(SIGINT, &sa, nullptr);
	sigaction(SIGTERM, &sa, nullptr);

	// Signal handling for ignoring silent failures for send. 
	struct sigaction sp{};
	sp.sa_handler = SIG_IGN;
	sigemptyset(&sp.sa_mask);
	sp.sa_flags = 0;
	sigaction(SIGPIPE, &sp, nullptr);

	// Setup the socket
	int server_fd = socket(AF_INET,SOCK_STREAM,0);
	if (server_fd < 0)
	{
		cerr << "Failed to create socket" << endl;
		return 1;
	}

	//Reuse the port after restart
	int opt = 1;
	if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
	{
		cerr << "Setsockopt failed: " << std::strerror(errno) << endl;
		close(server_fd);
		return 1;
	}

	// Build the struct that you want to bind to. 
	struct sockaddr_in server_addr{};
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(MYPORT);
	if( inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr) != 1 )
	{
		cerr << "Invalid Address: " << endl;
		close(server_fd);
		return 1;
	}
	memset(server_addr.sin_zero, '\0', sizeof(server_addr.sin_zero));

	// Bind the port
	int bind_server = bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr));
	if (bind_server < 0)
	{
		cerr << "Failed to bind socket" << endl;
		close(server_fd);
		return 1;
	}

	// Listen on that port
	int list_server = listen(server_fd,5);
	if (list_server < 0)
	{
		cerr << "Failed to Listen on Socket" << endl;
		close(server_fd);
		return 1;
	}
	cout << "Server is Listening on port " << MYPORT << endl;
	

	while(keep_running)
	{
		// Accept an incoming connection, and this will require new file descriptor for new client. 
		struct sockaddr_in client_addr {};
		socklen_t client_len = sizeof(client_addr);
		int client_fd = accept(server_fd,(struct sockaddr *)&client_addr, &client_len);
		// We handle this as a soft failure. 
		if (client_fd < 0)
		{
			if(errno == EINTR)
			{
				continue;
			}
			cerr << "Accept has failed: " << strerror(errno) << endl;
			continue;
		}

		// Seeing whom connected
		char client_ip[INET_ADDRSTRLEN];
		inet_ntop(AF_INET, &client_addr.sin_addr,client_ip, INET_ADDRSTRLEN);
		cout << "Accepted connection from " << client_ip << ":" << ntohs(client_addr.sin_port) << endl;

		// Have the server send default message everytime new client connects.
		if(!sendLine(client_fd, "220 minimta ready"))
		{
			close(client_fd);
			continue;
		}

		// We still want the client to send messages on the open port. 
		// Therefore, it needs to be in its own loop, until client ends and 
		// another one is started.  
		std::string buffer;
		std::string line;
		Session client_session {};
		
		while(readLine(client_fd, buffer, line))
		{
			string reply = handleCommand(client_session,line);
			if(!sendLine(client_fd, reply)) break;
			if(client_session.quit) break;
		}
		cout << "Closed connection from " << client_ip << ":" << ntohs(client_addr.sin_port) << endl;
		close(client_fd);
	}

	cout << "Shutting down gracefully...." << endl;
	close(server_fd);
	return 0;
}
