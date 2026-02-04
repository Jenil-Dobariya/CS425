# How to Run

1. Compile the code:

   ```
   make all
   ```

2. Run the server in one terminal:

   ```
   sudo ./server
   ```

3. Run the client in another terminal:
   ```
   sudo ./client
   ```

Note: Root privileges (sudo) are required to create raw sockets.

# TCP Handshake Implementation

## Introduction

This project implements the client side of a TCP three-way handshake using raw sockets as part of the CS425: Computer Networks course assignment. The TCP handshake is a fundamental connection establishment mechanism in the Transmission Control Protocol that ensures reliable communication between two network devices.

The TCP three-way handshake consists of three steps:

1. **SYN**: Client sends a SYN (synchronize) packet to the server with an initial sequence number
2. **SYN-ACK**: Server responds with a SYN-ACK (synchronize-acknowledge) packet, acknowledging the client's sequence number and providing its own sequence number
3. **ACK**: Client sends an ACK (acknowledge) packet to acknowledge the server's sequence number, completing the handshake

This implementation uses raw sockets to manually construct and send the TCP packets, providing a deeper understanding of the TCP handshake process beyond what's normally accessible through high-level socket APIs.

## TCP Handshake Process

In our implementation, the sequence numbers are predefined as per the assignment requirements:

| Step | Packet Type | Sequence Number | Acknowledgment Number |
| ---- | ----------- | --------------- | --------------------- |
| 1    | SYN         | 200             | N/A                   |
| 2    | SYN-ACK     | 400             | 201 (Client SEQ + 1)  |
| 3    | ACK         | 600             | 401 (Server SEQ + 1)  |

The sequence number flow works as follows:

- Client initiates with sequence number 200 (INITIAL_SEQ)
- Server responds with its sequence number 400 (SERVER_SYN_ACK_SEQ) and acknowledges client's sequence by incrementing it by 1 (200+1=201)
- Client finalizes with sequence number 600 (FINAL_SEQ) and acknowledges server's sequence by incrementing it by 1 (400+1=401)

This exchange establishes initial sequence numbers for both directions of the connection, allowing for ordered and reliable data transfer.

## Function Table

| Function Name          | Description                                                               |
| ---------------------- | ------------------------------------------------------------------------- |
| `calculate_checksum()` | Calculates TCP checksum for ensuring packet integrity during transmission |
| `send_syn_packet()`    | Constructs and sends the initial SYN packet to begin TCP handshake        |
| `receive_syn_ack()`    | Listens for and processes the SYN-ACK response from the server            |
| `send_final_ack()`     | Sends the final ACK packet to complete the TCP handshake                  |
| `main()`               | Main program function that orchestrates the handshake process             |

## Code Explanation

### Socket Creation and Setup

The client begins by creating a raw socket and configuring it to allow IP header inclusion:

```cpp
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
```

This allows us to manually construct both IP and TCP headers, which is necessary for implementing the handshake from scratch.

### Checksum Calculation

TCP uses a checksum to verify packet integrity. This function implements the checksum calculation algorithm:

```cpp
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
```

The checksum calculation involves adding up all 16-bit words in the packet (with one's complement arithmetic) and then taking the one's complement of the sum.

### SYN Packet Construction

The first packet in the handshake is a SYN packet with sequence number 200:

```cpp
void send_syn_packet(int sockfd, struct sockaddr_in *server_addr, char *packet, struct iphdr *ip, struct tcphdr *tcp)
{
    std::cout << "[+] Step 1: Sending SYN packet with sequence number " << INITIAL_SEQ << std::endl;

    // Filling in the IP Header
    ip->ihl = 5;
    ip->version = 4;
    /* ... other IP header fields ... */

    // Filling in the TCP Header
    tcp->source = htons(CLIENT_PORT);
    tcp->dest = htons(SERVER_PORT);
    tcp->seq = htonl(INITIAL_SEQ);
    tcp->ack_seq = 0;
    tcp->doff = 5;
    tcp->syn = 1;
    tcp->ack = 0;
    /* ... other TCP header fields ... */
}
```

Note how the SYN flag is set to 1, while the ACK flag is 0, indicating this is a connection initiation packet.

### Timeout Handling

The client implementation includes timeout handling to prevent indefinite waiting for the server's response during the handshake process:

```cpp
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
        struct timeval current_time;
        gettimeofday(&current_time, NULL);
        long elapsed_time = current_time.tv_sec - start_time.tv_sec;
        if (elapsed_time >= TIMEOUT)
        {
            std::cerr << "[-] Timeout waiting for SYN-ACK from server." << std::endl;
            close(sockfd);
            exit(EXIT_FAILURE);
        }

        // Packet reception and processing code...
    }
}
```

This timeout mechanism ensures that the client doesn't hang indefinitely if the server doesn't respond. The implementation:

1. Records the start time when beginning to wait for the SYN-ACK packet
2. Checks the elapsed time during each iteration of the receive loop
3. If the elapsed time exceeds the defined TIMEOUT value (10 seconds), the program terminates with an error message
4. This prevents resource waste and allows graceful handling of network communication failures

The TIMEOUT constant is defined at the beginning of the program (set to 10 seconds), providing a reasonable waiting period for normal network conditions while ensuring the program doesn't hang indefinitely.

### Receiving SYN-ACK

After sending the SYN packet, the client waits to receive the SYN-ACK response from the server:

```cpp
void receive_syn_ack(int sockfd)
{
    /* ... setup code ... */

    while (true)
    {
        /* ... timeout handling ... */

        int received_bytes = recvfrom(sockfd, buffer, sizeof(buffer), 0,
                                      (struct sockaddr *)&sender_addr, &sender_len);

        /* ... error handling ... */

        struct iphdr *recv_ip = (struct iphdr *)buffer;
        struct tcphdr *recv_tcp = (struct tcphdr *)(buffer + (recv_ip->ihl * 4));

        if (ntohs(recv_tcp->dest) == CLIENT_PORT &&
            recv_tcp->syn == 1 &&
            recv_tcp->ack == 1 &&
            ntohl(recv_tcp->seq) == SERVER_SYN_ACK_SEQ)
        {
            std::cout << "[+] Received SYN-ACK from server with sequence number "
                      << ntohl(recv_tcp->seq) << std::endl;
            break;
        }
    }
}
```

The function validates that the received packet has both SYN and ACK flags set, and that the sequence number matches the expected SERVER_SYN_ACK_SEQ (400).

### Sending Final ACK

Finally, the client sends the ACK packet to complete the handshake:

```cpp
void send_final_ack(int sockfd, struct sockaddr_in *server_addr, char *packet, struct iphdr *ip, struct tcphdr *tcp)
{
    std::cout << "[+] Step 3: Sending final ACK with sequence number " << FINAL_SEQ << std::endl;

    tcp->syn = 0;
    tcp->ack = 1;
    tcp->seq = htonl(FINAL_SEQ);
    tcp->ack_seq = htonl(SERVER_ACK_NUM);
    /* ... checksum calculation ... */

    if (sendto(sockfd, packet, ip->tot_len, 0, (struct sockaddr *)server_addr, sizeof(*server_addr)) < 0)
    {
        std::cerr << "[-] Error sending final ACK: " << strerror(errno) << std::endl;
        exit(EXIT_FAILURE);
    }

    std::cout << "[+] TCP handshake completed successfully!" << std::endl;
}
```

In this final step, the SYN flag is cleared and only the ACK flag is set. The sequence number is set to FINAL_SEQ (600) and the acknowledgment number is set to SERVER_ACK_NUM (401), which is the server's sequence number plus one.

## **Authors**

1. **Jenil Dobariya**

   - **Roll Number:** 220385
   - **Email:** dobariyajb22@iitk.ac.in

2. **Prem Kansagra**

   - **Roll Number:** 220816
   - **Email:** premk22@iitk.ac.in

3. **Raj Vinayak Meena**
   - **Roll Number:** 220861
   - **Email:** rajvm22@iitk.ac.in
