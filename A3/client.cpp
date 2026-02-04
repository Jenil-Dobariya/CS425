/*

    Client TCP Handshake Simulation using Raw Sockets

    This program manually constructs and sends TCP packets (SYN and ACK)
    to initiate a 3-way TCP handshake with a server, simulating the TCP
    connection process using raw sockets.

    It sends a SYN packet, waits for a SYN-ACK from the server, and then
    sends a final ACK to complete the handshake.

 */

#include <iostream>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <errno.h>

// Define constants
#define SERVER_PORT 12345
#define CLIENT_PORT 54321
#define SERVER_IP "127.0.0.1"

// TCP Flags
#define TCP_FIN 0x01
#define TCP_SYN 0x02
#define TCP_RST 0x04
#define TCP_PSH 0x08
#define TCP_ACK 0x10

// Packet Constants
#define INITIAL_SEQ 200
#define FINAL_SEQ 600
#define SERVER_SYN_ACK_SEQ 400
#define SERVER_ACK_NUM (SERVER_SYN_ACK_SEQ + 1)
#define TIMEOUT 10 // seconds

// Pseudo header for TCP checksum calculation
struct pseudo_header
{
    unsigned int source_address;
    unsigned int dest_address;
    unsigned char placeholder;
    unsigned char protocol;
    unsigned short tcp_length;
    struct tcphdr tcp;
};

// Function to calculate TCP checksum for the given buffer.
unsigned short calculate_checksum(unsigned short *ptr, int nbytes)
{
    unsigned long sum;
    unsigned short oddbyte;
    unsigned short answer;

    sum = 0;
    while (nbytes > 1)
    {
        sum += *ptr++;
        nbytes -= 2;
    }
    if (nbytes == 1)
    {
        oddbyte = 0;
        *((unsigned char *)&oddbyte) = *(unsigned char *)ptr;
        sum += oddbyte;
    }

    sum = (sum >> 16) + (sum & 0xffff);
    sum = sum + (sum >> 16);
    answer = (unsigned short)~sum;

    return answer;
}

// Constructs and sends a TCP SYN packet to initiate the handshake.
void send_syn_packet(int sockfd, struct sockaddr_in *server_addr, char *packet, struct iphdr *ip, struct tcphdr *tcp)
{
    std::cout << "[+] Step 1: Sending SYN packet with sequence number " << INITIAL_SEQ << std::endl;

    // Filling in the IP Header
    ip->ihl = 5;
    ip->version = 4;
    ip->tos = 0;
    ip->tot_len = sizeof(struct iphdr) + sizeof(struct tcphdr);
    ip->id = htons(CLIENT_PORT);
    ip->frag_off = 0;
    ip->ttl = 64;
    ip->protocol = IPPROTO_TCP;
    ip->saddr = inet_addr(SERVER_IP);
    ip->daddr = server_addr->sin_addr.s_addr;

    // Filling in the TCP Header
    tcp->source = htons(CLIENT_PORT);
    tcp->dest = htons(SERVER_PORT);
    tcp->seq = htonl(INITIAL_SEQ);
    tcp->ack_seq = 0;
    tcp->doff = 5;
    tcp->syn = 1;
    tcp->ack = 0;
    tcp->window = htons(5840);
    tcp->check = 0;

    // Calculating the checksum value
    struct pseudo_header psh;
    psh.source_address = ip->saddr;
    psh.dest_address = ip->daddr;
    psh.placeholder = 0;
    psh.protocol = IPPROTO_TCP;
    psh.tcp_length = htons(sizeof(struct tcphdr));
    memcpy(&psh.tcp, tcp, sizeof(struct tcphdr));
    tcp->check = calculate_checksum((unsigned short *)&psh, sizeof(psh));

    // Sending SYN
    if (sendto(sockfd, packet, ip->tot_len, 0, (struct sockaddr *)server_addr, sizeof(*server_addr)) < 0)
    {
        std::cerr << "[-] Error sending SYN packet: " << strerror(errno) << std::endl;
        exit(EXIT_FAILURE);
    }
}

// Waits to receive the SYN-ACK response from the server.
void receive_syn_ack(int sockfd)
{
    char buffer[4096];
    struct sockaddr_in sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    std::cout << "[+] Step 2: Waiting for SYN-ACK from server..." << std::endl;

    struct timeval start_time;
    gettimeofday(&start_time, NULL);

    while (true)
    {   
        // Check for timeout
        struct timeval current_time;
        gettimeofday(&current_time, NULL);
        long elapsed_time = current_time.tv_sec - start_time.tv_sec;
        if (elapsed_time >= TIMEOUT)
        {
            std::cerr << "[-] Timeout waiting for SYN-ACK from server." << std::endl;
            close(sockfd);
            exit(EXIT_FAILURE);
        }

        // read the incoming packet
        memset(buffer, 0, sizeof(buffer));
        int received_bytes = recvfrom(sockfd, buffer, sizeof(buffer), 0, (struct sockaddr *)&sender_addr, &sender_len);

        // Check for errors in receiving the packet
        if (received_bytes < 0)
        {
            std::cerr << "[-] Error receiving packet: " << strerror(errno) << std::endl;
            exit(EXIT_FAILURE);
        }

        struct iphdr *recv_ip = (struct iphdr *)buffer;
        struct tcphdr *recv_tcp = (struct tcphdr *)(buffer + (recv_ip->ihl * 4));
        
        // Check if the received packet is a SYN-ACK
        if (ntohs(recv_tcp->dest) == CLIENT_PORT &&
            recv_tcp->syn == 1 &&
            recv_tcp->ack == 1 &&
            ntohl(recv_tcp->seq) == SERVER_SYN_ACK_SEQ)
        {
            std::cout << "[+] Received SYN-ACK from server with sequence number " << ntohl(recv_tcp->seq) << std::endl;
            break;
        }
    }
}

// Sends the final ACK to complete the TCP handshake.
void send_final_ack(int sockfd, struct sockaddr_in *server_addr, char *packet, struct iphdr *ip, struct tcphdr *tcp)
{
    std::cout << "[+] Step 3: Sending final ACK with sequence number " << FINAL_SEQ << std::endl;

    // Filling in the IP Header
    tcp->syn = 0;
    tcp->ack = 1;
    tcp->seq = htonl(FINAL_SEQ);
    tcp->ack_seq = htonl(SERVER_ACK_NUM);
    tcp->check = 0;

    // Calculating the checksum value
    struct pseudo_header psh;
    psh.source_address = ip->saddr;
    psh.dest_address = ip->daddr;
    psh.placeholder = 0;
    psh.protocol = IPPROTO_TCP;
    psh.tcp_length = htons(sizeof(struct tcphdr));
    memcpy(&psh.tcp, tcp, sizeof(struct tcphdr));
    tcp->check = calculate_checksum((unsigned short *)&psh, sizeof(psh));

    // Sending final ACK
    if (sendto(sockfd, packet, ip->tot_len, 0, (struct sockaddr *)server_addr, sizeof(*server_addr)) < 0)
    {
        std::cerr << "[-] Error sending final ACK: " << strerror(errno) << std::endl;
        exit(EXIT_FAILURE);
    }

    std::cout << "[+] TCP handshake completed successfully!" << std::endl;
}

int main()
{
    // Create a raw socket
    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_TCP);
    if (sockfd < 0)
    {
        std::cerr << "[-] Socket creation failed: " << strerror(errno) << std::endl;
        return EXIT_FAILURE;
    }

    // Enable custom IP headers
    int one = 1;
    if (setsockopt(sockfd, IPPROTO_IP, IP_HDRINCL, &one, sizeof(one)) < 0)
    {
        std::cerr << "[-] setsockopt() failed: " << strerror(errno) << std::endl;
        return EXIT_FAILURE;
    }

    // Set up the destination address
    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = inet_addr(SERVER_IP);

    // Packet buffer and header pointers
    char packet[4096];
    memset(packet, 0, sizeof(packet));
    struct iphdr *ip = (struct iphdr *)packet;
    struct tcphdr *tcp = (struct tcphdr *)(packet + sizeof(struct iphdr));

    // Performing TCP handshake
    send_syn_packet(sockfd, &server_addr, packet, ip, tcp);
    receive_syn_ack(sockfd);
    send_final_ack(sockfd, &server_addr, packet, ip, tcp);

    close(sockfd);
    return 0;
}
