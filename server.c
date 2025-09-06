#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/time.h>
#include <errno.h>
#include <signal.h>  // to handle ctrl+c termination of server


// macros

#define PORT 2000
#define MAX_CLIENTS 5
#define BACKLOG MAX_CLIENTS+10
#define BUF 256


// global variables

int server_fd;
struct sockaddr_in server_addr;


// ctrl+c handler

void sigint_handler(int signum){
	if(signum==SIGINT){
		printf("terminating server\n");
		close(server_fd);
		exit(0);
	}
}





// function for receiving messages from a client
void talk(const int client_fd, const int port){
	
	// setting timeout for client socket
	struct timeval timeout;
	timeout.tv_sec=15;
	timeout.tv_usec=0;
	
	int setsockopt_ret=setsockopt(client_fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	if(setsockopt_ret==-1){
		printf("setting client socket option failed\n");
		printf("continuing without it\n");
	}
	
	char buf[BUF];
	while(1){
		
		memset(buf, 0, BUF);	// clearing up the buffer
		
		int recv_bytes=recv(client_fd, buf, BUF-1, 0);
		
		if(recv_bytes<0){
			if(errno == EAGAIN || errno == EWOULDBLOCK){
				printf("receive timed out.. continuing..\n");		// you will also receive this message if no message is received within
															// timeout.tv_sec seconds (15 seconds in this case)
			}
			else printf("error while receiving the message from client\ncontinuing..\n");		
			
			continue;
		}
		
		else if(recv_bytes==0){
			printf("client called unconditional termination\n");
			close(client_fd);
			break;
		}
		
		buf[recv_bytes]='\0';
		
		printf("msg: %s \n", buf);
		
		if(strcmp(buf,"close")==0){
			printf("client at port: %d wants to close the connection\nclosing...\n",port);
			close(client_fd);
			break;
		}
	}
	
	printf("port: %d closed\n", port);
	
	return;

}


// accept clients here

void acceptor_process(){
	
	while(1){
	
		struct sockaddr_in client_addr;
		socklen_t client_len = sizeof(client_addr);
		
		int client_fd = accept(server_fd, (struct sockaddr*)(&client_addr), &client_len);

		if(client_fd == -1){
			printf("error in accept\ncontinuing");
			continue;
		}
		
		
		char ip[INET_ADDRSTRLEN];
		if(inet_ntop(AF_INET, &client_addr.sin_addr.s_addr , ip, INET_ADDRSTRLEN)==NULL){
			printf("error fetching the ip address of client\nshutting down the client and continuing\n");
			close(client_fd);
			continue;
		}
		
		printf("new connection has been made with client\nat ip: %s and port %d\n", ip , ntohs(client_addr.sin_port));
		
		// now this client needs to be sent to talk function
		
		int id = fork();
		if(id==-1){
			printf("error while forking in accept\ncontinuing\n");
			close(client_fd);
			continue;
		
		}
		
		if(id==0){
			talk(client_fd,ntohs(client_addr.sin_port));
			
			// this child process now will go into talk
			// lets kill it after talk is done
			
			exit(0);
		}
		else close(client_fd);
		
		
	}
	
	
}


int main(){


	// there will be several child processes that will be made in this code
	// that is why we need to handle their cleanup in an effective way
	// if a child thread finishes, SIGCHLD is sent to the parent, which is then expected to be collected by the parent using wait()
	// we dont want to worry about all that
	
	// that is why we will ignore the SIGCHLD using sigaction
	
	
	struct sigaction sa;
	sa.sa_handler = SIG_IGN; 		// handler is SIG_IGN beacuse we want to ignore SIG_CHLD
	sa.sa_flags = SA_NOCLDWAIT; 		// this flag ensures no zombie process is left at all, can be skipped but should not
	sigaction(SIGCHLD, &sa, NULL);
	
	

	signal(SIGINT, sigint_handler); // handle ctrl+c termination
	
	
	// making socket
	server_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if(server_fd==-1){
		printf("error making the server socket\n");
		return 1;
	}
	
	// setting up the server address
	memset(&server_addr, 0, sizeof(struct sockaddr_in));
	server_addr.sin_family=AF_INET;
	server_addr.sin_addr.s_addr=INADDR_ANY;
	server_addr.sin_port = htons(PORT);
	
	
	//setting socket option as SO_REUSEADDR 
	int opt=1;
	int setsockopt_ret=setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));	// reuse the same port after closing
	if(setsockopt_ret==-1){
		printf("setting server socket option failed\n");
		printf("continuing without it\n");
	}
	
	// bind
	int bind_ret = bind(server_fd, (struct sockaddr*)&server_addr, sizeof(server_addr));
	if(bind_ret==-1){
		perror("err :");
		close(server_fd);
		return 2;
	}
	
	printf("bind done\n");
	printf("server running on port: %d\n", ntohs(server_addr.sin_port));
	
	
	int listen_ret = listen(server_fd, BACKLOG);
	if(listen_ret == -1){
		printf("error in listen\n");
		close(server_fd);
		return 3;
	}
	
	printf("listening for incoming connections\n");
	
	
	
	acceptor_process();

	
	
	close(server_fd);
	printf("connection finished\n");

	return 0;
}









