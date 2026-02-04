# Terminal Based Multithreaded Chat Server

## Overview

A high-performance terminal based chat server supporting direct messaging, group chats, and broadcasting with parallelization and error handling. Built using C++11 threads along with mutexes for synchronization.

## Command Reference

| Command            | Syntax                         | Example                         |
| ------------------ | ------------------------------ | ------------------------------- |
| **Direct Message** | `/msg <user> <message>`        | `/msg Shiv Hello!`              |
| **Group Message**  | `/group_msg <group> <message>` | `/group_msg cs425 Meeting at 3`  |
| **Broadcast**      | `/broadcast <message>`         | `/broadcast Server restarting!` |
| **Create Group**   | `/create_group <name>`         | `/create_group developers`      |
| **Join Group**     | `/join_group <name>`           | `/join_group testers`           |
| **Leave Group**    | `/leave_group <name>`          | `/leave_group managers`         |
| **Exit**           | `/exit`                        | `/exit`                         |

## Execution Guide
### Dependencies
```
- C++17 or later compiler
- POSIX environment (Linux/macOS)
- pthread library
```
### Compilation & Run
```
g++ -std=c++17 -pthread server_grp.cpp -o server
./server
```
### Client Connection
```
nc 127.0.0.1 12345
# Follow authentication prompts
```

## Key Features 
- User authentication (username and password verification).
- Private messaging between users using the `/msg` command.
- Group messaging using the `/group_msg` command.
- Broadcasting messages to all users with `/broadcast`.
- Group management:
      Creating a group using `/create_group`.
      Joining a group using `/join_group`.
      Leaving a group using `/leave_group`.
- Server logging for errors and events.
- Multi-threaded server handling multiple client connections.

All the features asked in the assignment have been implemented and tested thoroughly.

## Design Choices
- Thread per Connection:  
  - Each client connection is handled by a separate thread.  
  ```thread(&Server::requestHandler, this, client_socket).detach();```
  - Why? : Threads allow handling multiple clients simultaneously without blocking, keeping the server responsive. A new process per       
    connection would have meant a new virtual address space for each new client which could increase the load on the server and could be 
    proven resource-intensive.

- Synchronization with Mutex:
  - We used `mutex` and `lock_guard` to handle shared resources like `clients` and `groups`.
  - Why? : Ensures data integrity when multiple threads access shared data, preventing race conditions.

- Centralized Logging:  
  - A `Logger` class with a static `mutex` for synchronized logging.
  - Why? : To prevent jumbled logs when multiple threads write simultaneously. This design ensures logs are clear and chronological.

- Command Parser:  
  - Commands are parsed using the `extractWords` function, breaking input into vector elements.
  - Why? : Simplifies command handling by providing a structured way to access command arguments.

- User Management:  
  - User credentials are stored in an `unordered_map` loaded from a file.
  - Why? : Quick lookup (Due to the use of Hashing) for authentication and simplicity in implementation.

- Deadlock Prevention:
  - RAII Locking: lock_guard ensures mutex release
  - Narrow Critical Sections: Minimal code inside lock blocks
  - Hierarchical Locking Order: 1. Client map → 2. Group map → 3. Logger
  
Above are the design choices that we made before starting the implementation of the server file for the assignment.

## Implementation  

### Important Functions  

| Class            | Responsibility     | Key Methods                           |
| ---------------- | ------------------ | ------------------------------------- |
| `Users`          | Authentication     | `checkCredentials()`                  |
| `Chat`           | Messaging Logic    | `sendMessage()`, `sendGroupMessage()` |
| `Middleware`     | Session Management | `Authenticate()`                      |
| `RequestHandler` | Command Processing | `requestHandler()`                    |

1. **Authentication** (`string Authenticate(int client_socket)`)  
   - Prompts the user for a username and password.  
   - Checks credentials against `users.txt`.  
   - Ensures the same user isn’t logged in from some other device.  

2. **Message Handling** (`bool sendMessage(const string &client_name, const string &message)`)  
   - Sends messages to specific users, groups, or broadcasts.  
   - Checks if the recipient is online before sending.  

3. **Group Management** (`void createGroup(int client_socket, const string &client_name, const string &group_name)`,  
                         `void joinGroup(int client_socket, const string &client_name, const string &group_name)`,  
                         `void leaveGroup(int client_socket, const string &client_name, const string &group_name)`)
   - Allows users to create, join, and leave groups.
   - Ensures only group members can send messages within the group.  

4. **Client Handling** (`void requestHandler(int client_socket)`)  
   - Authenticates users.  
   - Listens for client commands and processes them accordingly.  
   - Handles client disconnection.  

5. **Server Start** (`void start()`)  
   - Initializes the server socket.  
   - Accepts new client connections and creates a new thread for each.  

### Critical Paths
**Authentication Flow**
```
Client Connect → Credential Check → Session Registration → Join Notification
```
**Message Pipeline**
```
Command Parse → ACL Check → Target Resolution → Delivery → Error Feedback
```

1. **Server Initialization**  
   - The server starts and listens for connections.  

2. **Client Connection**  
   - A new thread is created for each client.  

3. **User Authentication**  
   - The client enters a username and password.  
   - If valid, they proceed; otherwise, they are disconnected.  

4. **Message Handling**  
   - The client can send private messages, group messages, or broadcast messages.  

5. **Group Management**  
   - Users can create, join, or leave groups.  

6. **Client Exit**  
   - When a client disconnects, they are removed from the system.

## Testing  

1. **Correctness Testing**  
   - Verified that users can log in with valid credentials.  
   - Ensured private messages are correctly delivered to the intended recipient.  
   - Checked that group messages reach only group members.  
   - Ensured broadcast messages are sent to all connected clients.  

2. **Stress Testing**  
   - Connected multiple clients simultaneously to test concurrency.  
   - Sent rapid sequences of messages to check for race conditions.  
   - Tested group creation, joining, and leaving under high load.  

3. **Edge Case Testing**  
   - Tried logging in with an invalid username or password.  
   - Attempted to send messages to offline users.  
   - Sent messages to non-existent groups.  
   - Checked system behavior when a user leaves a group with only one member.
 
4. **Concurrency Testing (Parallel Scripts)**  
   - Created multiple client scripts that log in at the same time.  
   - Simulated multiple users sending messages concurrently.  
   - Verified that no data corruption or race conditions occurred.  
   - Ensured proper synchronization in handling shared resources (users, groups, and messages).  

## Server Restrictions and Constraints  

### Connection Limitations  
•⁠  ⁠The server listens on a fixed port (⁠ 12345 ⁠).  
•⁠  ⁠The maximum number of clients is limited by system resources (CPU, memory, and network).  
•⁠  ⁠The backlog queue for pending connections is set to *5* (⁠ listen(server_socket, 5) ⁠).  

### Group Chat Limitations  
•⁠  ⁠Users must manually create and join groups; there is no automatic membership.  
•⁠  ⁠A user can only send messages to a group they have joined.  
•⁠  ⁠A group is deleted when its last member leaves.  
•⁠  ⁠There is no upper limit on the number of groups that can be created (depends on available memory).  

### Messaging Constraints  
•⁠  ⁠Maximum message size per transmission: *4096 bytes* (⁠ BUFF_SIZE = 4096 ⁠).  
•⁠  ⁠No message history is stored (messages are not saved after a session ends).  
•⁠  ⁠The server does not support message encryption, meaning all data is sent in plain text.  

### User Management Restrictions  
•⁠  ⁠Users must already exist in ⁠ users.txt ⁠; new users cannot register dynamically.  
•⁠  ⁠A user cannot be logged in from multiple devices at the same time.  
•⁠  ⁠No "forgot password" or account recovery mechanism is implemented.  

### Server Security and Synchronization  
•⁠  ⁠The server does not implement advanced security measures (e.g., TLS encryption, firewalls).  
•⁠  ⁠Uses ⁠ mutex ⁠ to prevent race conditions when multiple clients send/receive messages simultaneously.  
•⁠  ⁠The system relies on the operating system’s thread scheduler to manage concurrent execution.

The server's architecture allows for easy modification of these parameters through environment variables or configuration files, making it adaptable to various deployment scenarios and performance requirements.

## Edge Cases Handled After Testing

1. **Single Session Enforcement**
   ```
   Users cannot login from multiple devices (`Already logged in` error)
   ```
2. **Group Messaging Integrity**
   ```
   - Non-members can't send to groups
   - Left members can't message until rejoining
   - Duplicate group creation prevented
   ```
3. **Atomic Group Operations**
   ```
   - Join/leave attempts validated before execution
   - Automatic group deletion when empty
   ```
4. **Real-time Presence Tracking**
   ```
   - Instant notifications for user joins/leaves
   - Active user validation for direct messages
   ```
5. **Synchronized Resource Management**
   ```
   - Thread-safe client/group data structures
   - Ordered console logging with mutex protection
   ```
6. **Comprehensive Error Messaging**
   ```
   - 15+ specific error types with resolution guidance
   - Contextual feedback for invalid operations
   ```

## Contribution of Each Member  

| Member  | Roll Number | Contribution (%) | Tasks Handled |
|---------|-----|-------------|----------------|
| **Prem Kansagra**  |220816| 33.33% | Tested the code, found edge cases, made the final version, and wrote the README file. |
| **Raj Vinayak Meena**   |220861| 33.33% | Created the first and original version of the code from sources mentioned below. |
| **Jenil Dobariya** |220385| 33.33% | Edited the code, parallelized it, added locks, and made the intermediate version. |

## Sources Referred  

The following resources were referenced while implementing this assignment:  

- **Books & Documentation:**  
  - Computer Networking: A Top-down Approach : Book by Jim Kurose and Keith W. Ross (Socket Programming Reference)
  - C++ Standard Library documentation for `thread`, `mutex`, `unordered_map`  
  - Linux manual pages (`man socket`, `man pthreads`)  

- **Online Blogs & Websites:**  
  - GeeksforGeeks: Multi-threaded server implementation in C++  
  - Stack Overflow: Solutions for handling multiple client connections  
  - TutorialsPoint: Understanding mutex locks in C++  

- **Example Code & References:**  
  - Basic socket programming examples from GitHub  
  - Open-source chat server implementations for inspiration  

## Declaration  

We, **Prem, Raj, and Jenil**, declare that this assignment was completed by us and does not contain any plagiarized content. Any references used have been cited in the **Sources Referred** section.  

## Feedback  

### What We Liked  
- The assignment was a great `hands-on` experience in socket programming and concurrency.  
- Helped in understanding synchronization techniques using `mutex locks`.  
- Writing `test scripts for parallel execution` was an interesting challenge.  

### Suggestions for Improvement  
• A predefined `testing framework` could be provided to verify server performance under load.  
• Additional guidance on handling security (`encryption`, authentication best practices) would be useful.  
• A larger-scale assignment, possibly integrating a `database`, could make the project more realistic.  

### Citations:
- [1] https://ppl-ai-file-upload.s3.amazonaws.com/web/direct-files/51558337/5f16195e-0652-4ea1-ab81-318ed222b9c1/server_grp.cpp
- [2] https://ppl-ai-file-upload.s3.amazonaws.com/web/direct-files/51558337/e880ad10-e2c3-4702-b3d0-cb941078b902/paste-2.txt
