#include <iostream>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <errno.h>

// Define constants
#define SERVER_PORT 12345
#define SERVER_IP "127.0.0.1"
#define CLIENT_PORT 54321
#define CLIENT_IP "127.0.0.1"

// TCP Flags
#define TCP_FIN 0x01
#define TCP_SYN 0x02
#define TCP_RST 0x04
#define TCP_PSH 0x08
#define TCP_ACK 0x10

// Packet Constants
#define INITIAL_SEQ 200
#define FINAL_SEQ 600

// Pseudo header for TCP checksum calculation
struct pseudo_header {
    unsigned int source_address;
    unsigned int dest_address;
    unsigned char placeholder;
    unsigned char protocol;
    unsigned short tcp_length;
    struct tcphdr tcp;
};

// Function to calculate TCP checksum
unsigned short calculate_checksum(unsigned short *ptr, int nbytes) {
    unsigned long sum;
    unsigned short oddbyte;
    unsigned short answer;

    sum = 0;
    while (nbytes > 1) {
        sum += *ptr++;
        nbytes -= 2;
    }
    if (nbytes == 1) {
        oddbyte = 0;
        *((unsigned char *)&oddbyte) = *(unsigned char *)ptr;
        sum += oddbyte;
    }

    sum = (sum >> 16) + (sum & 0xffff);
    sum = sum + (sum >> 16);
    answer = (unsigned short)~sum;
    
    return answer;
}

void print_tcp_flags(struct tcphdr *tcp) {
    std::cout << "[+] TCP Flags: "
              << " SYN: " << tcp->syn
              << " ACK: " << tcp->ack
              << " FIN: " << tcp->fin
              << " RST: " << tcp->rst
              << " PSH: " << tcp->psh
              << " SEQ: " << ntohl(tcp->seq) << std::endl;
}

int main() {
    int sockfd;
    struct sockaddr_in server_addr;
    char buffer[4096];
    int received_bytes;
    
    // Create a raw socket
    sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_TCP);
    if (sockfd < 0) {
        perror("Error creating socket");
        exit(EXIT_FAILURE);
    }
    
    // Set socket option to include IP header
    int one = 1;
    const int *val = &one;
    if (setsockopt(sockfd, IPPROTO_IP, IP_HDRINCL, val, sizeof(one)) < 0) {
        perror("Error setting IP_HDRINCL");
        close(sockfd);
        exit(EXIT_FAILURE);
    }
    
    // Initialize server address structure
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = inet_addr(SERVER_IP);
    
    // Allocate memory for packet
    char packet[4096];
    memset(packet, 0, 4096);
    
    // IP header
    struct iphdr *ip = (struct iphdr *)packet;
    
    // TCP header
    struct tcphdr *tcp = (struct tcphdr *)(packet + sizeof(struct iphdr));
    
    // Fill IP header
    ip->ihl = 5;
    ip->version = 4;
    ip->tos = 0;
    ip->tot_len = sizeof(struct iphdr) + sizeof(struct tcphdr);
    ip->id = htons(54321);
    ip->frag_off = 0;
    ip->ttl = 64;
    ip->protocol = IPPROTO_TCP;
    ip->check = 0;
    ip->saddr = inet_addr(CLIENT_IP);
    ip->daddr = server_addr.sin_addr.s_addr;
    
    // Fill TCP header for SYN packet
    tcp->source = htons(CLIENT_PORT);
    tcp->dest = htons(SERVER_PORT);
    tcp->seq = htonl(INITIAL_SEQ);
    tcp->ack_seq = 0;
    tcp->doff = 5; // TCP header size in 32-bit words
    tcp->fin = 0;
    tcp->syn = 1;  // SYN flag
    tcp->rst = 0;
    tcp->psh = 0;
    tcp->ack = 0;
    tcp->urg = 0;
    tcp->window = htons(5840);
    tcp->check = 0;
    tcp->urg_ptr = 0;
    
    // Calculate TCP checksum
    struct pseudo_header psh;
    psh.source_address = inet_addr(CLIENT_IP);
    psh.dest_address = server_addr.sin_addr.s_addr;
    psh.placeholder = 0;
    psh.protocol = IPPROTO_TCP;
    psh.tcp_length = htons(sizeof(struct tcphdr));
    
    memcpy(&psh.tcp, tcp, sizeof(struct tcphdr));
    
    tcp->check = calculate_checksum((unsigned short *)&psh, sizeof(struct pseudo_header));
    
    // Send SYN packet
    if (sendto(sockfd, packet, ip->tot_len, 0, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Error sending SYN packet");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    std::cout << "[+] Sent SYN packet to " << SERVER_IP << std::endl;
    
    // Receive SYN-ACK from server
    struct sockaddr_in sender_addr;
    socklen_t sender_len = sizeof(sender_addr);
    
    // Loop to receive and parse packets until we get the SYN-ACK
    while (1) {
        memset(buffer, 0, sizeof(buffer));
        received_bytes = recvfrom(sockfd, buffer, sizeof(buffer), 0, (struct sockaddr *)&sender_addr, &sender_len);
        
        if (received_bytes < 0) {
            perror("Error receiving packet");
            close(sockfd);
            exit(EXIT_FAILURE);
        }
        
        // Parse IP and TCP headers from received packet
        struct iphdr *recv_ip = (struct iphdr *)buffer;
        struct tcphdr *recv_tcp = (struct tcphdr *)(buffer + (recv_ip->ihl * 4));

        
        // Check if this is the SYN-ACK packet we're expecting
        if (ntohs(recv_tcp->source) == SERVER_PORT && 
        ntohs(recv_tcp->dest) == CLIENT_PORT && 
        recv_tcp->syn == 1 && 
        recv_tcp->ack == 1 &&
        ntohl(recv_tcp->seq) == 400) {
            
            print_tcp_flags(recv_tcp);
            std::cout << "[+] Received SYN-ACK from " << SERVER_IP << std::endl;
            break;
        }
    }
    
    // Send final ACK
    
    // Modify the packet for ACK
    tcp->syn = 0;
    tcp->ack = 1;
    tcp->seq = htonl(FINAL_SEQ);
    tcp->ack_seq = htonl(401); // SYN-ACK seq + 1
    
    // Recalculate checksum
    memset(&psh, 0, sizeof(struct pseudo_header));
    psh.source_address = inet_addr(CLIENT_IP);
    psh.dest_address = server_addr.sin_addr.s_addr;
    psh.placeholder = 0;
    psh.protocol = IPPROTO_TCP;
    psh.tcp_length = htons(sizeof(struct tcphdr));
    
    memcpy(&psh.tcp, tcp, sizeof(struct tcphdr));
    
    tcp->check = 0;
    tcp->check = calculate_checksum((unsigned short *)&psh, sizeof(struct pseudo_header));
    
    // Send final ACK
    if (sendto(sockfd, packet, ip->tot_len, 0, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Error sending ACK packet");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    std::cout << "[+] Sent ACK packet to " << SERVER_IP << std::endl;
    
    // Close socket
    close(sockfd);
    
    return 0;
}

