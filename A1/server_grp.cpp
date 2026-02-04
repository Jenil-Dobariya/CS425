#include <iostream>
#include <string>
#include <cstring>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <thread>
#include <mutex>
#include <fstream>
#include <sstream>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
using namespace std;

const int BUFF_SIZE = 4096;

const string MSG = "/msg";
const string GROUP_MSG = "/group_msg";
const string BROADCAST_MSG = "/broadcast";

const string CREATE_GRP = "/create_group";
const string JOIN_GRP = "/join_group";
const string LEAVE_GRP = "/leave_group";

const string EXIT = "/exit";

class Logger
{
private:
    static mutex log_mutex;

public:
    static void log(const string &message)
    {
        lock_guard<mutex> lock(log_mutex);
        cout << message << endl;
    }
    static void error(const string &message)
    {
        lock_guard<mutex> lock(log_mutex);
        cerr << message << endl;
    }
};
mutex Logger::log_mutex;

vector<string> extractWords(const string &input)
{
    stringstream ss(input);
    string word;
    vector<string> words;

    while (ss >> word)
    {
        words.push_back(word);
    }

    if (words[0] == BROADCAST_MSG)
    {
        for (long unsigned int i = 2; i < words.size(); i++)
        {
            words[1] += " " + words[i];
        }
    }
    else if (words[0] == MSG || words[0] == GROUP_MSG)
    {
        for (long unsigned int i = 3; i < words.size(); i++)
        {
            words[2] += " " + words[i];
        }
    }

    return words;
}

class Users
{
private:
    unordered_map<string, string> users;

protected:
    Users()
    {
        ifstream file("users.txt");
        string line;
        while (getline(file, line))
        {
            istringstream iss(line);
            string username, password;
            if (getline(iss, username, ':') && getline(iss, password))
            {
                users[username] = password;
            }
        }
    }

public:
    bool checkCredentials(const string &username, const string &password)
    {
        if (users.find(username) == users.end() || users[username] != password)
        {
            return false;
        }

        return true;
    }
};

class Chat
{
protected:
    unordered_map<string, int> clients;
    unordered_map<string, unordered_set<string>> groups;
    mutex mtx;

protected:
    void sendMessage(int client_socket, const string &message)
    {
        send(client_socket, message.c_str(), message.size(), 0);
    }

    bool sendMessage(const string &client_name, const string &message)
    {
        lock_guard<mutex> lock(mtx);
        if (clients.find(client_name) == clients.end())
        {
            Logger::error("Error: User '" + client_name + "' is not connected.");
            return false;
        }
        send(clients[client_name], message.c_str(), message.size(), 0);
        return true;
    }

    void sendGroupMessage(int client_socket, const string &message, const string &group_name)
    {
        lock_guard<mutex> lock(mtx);

        if (groups.find(group_name) == groups.end())
        {
            sendMessage(client_socket, "Group " + group_name + " does not exist.");
            return;
        }

        string sender_name;
        for (const auto &[name, socket] : clients)
        {
            if (socket == client_socket)
            {
                sender_name = name;
                break;
            }
        }

        if (groups[group_name].count(sender_name) == 0)
        {
            sendMessage(client_socket, "You are not a member of " + group_name + ", so you cannot send messages to it.");
            return;
        }

        for (const auto &member : groups[group_name])
        {
            if (clients.find(member) == clients.end())
            {
                continue;
            }

            int member_socket = clients[member];
            if (member_socket != client_socket)
            {
                sendMessage(member_socket, "[Group " + group_name + "] " + sender_name + ": " + message);
            }
        }
    }

    void broadcastMessage(int client_socket, const string &message)
    {
        lock_guard<mutex> lock(mtx);
        for (const auto &[name, member_socket] : clients)
        {
            if (member_socket != client_socket)
            {
                sendMessage(member_socket, message);
            }
        }
    }

    void createGroup(int client_socket, const string &client_name, const string &group_name)
    {
        lock_guard<mutex> lock(mtx);

        if (groups.find(group_name) != groups.end())
        {
            sendMessage(client_socket, "Group " + group_name + " already exists. Choose a different name.");
            return;
        }

        groups[group_name] = {client_name};
        sendMessage(client_socket, "Group " + group_name + " created successfully.");
    }

    void joinGroup(int client_socket, const string &client_name, const string &group_name)
    {
        {
            lock_guard<mutex> lock(mtx);

            if (groups.find(group_name) == groups.end())
            {
                sendMessage(client_socket, "Group " + group_name + " does not exist.");
                return;
            }

            if (groups[group_name].count(client_name))
            {
                sendMessage(client_socket, "You are already a member of " + group_name + ".");
                return;
            }

            groups[group_name].insert(client_name);
        }

        sendMessage(client_socket, "You joined the group " + group_name + ".");
    }

    void leaveGroup(int client_socket, const string &client_name, const string &group_name)
    {
        lock_guard<mutex> lock(mtx);

        if (groups.find(group_name) == groups.end())
        {
            sendMessage(client_socket, "Group " + group_name + " does not exist.");
            return;
        }

        if (groups[group_name].count(client_name) == 0)
        {
            sendMessage(client_socket, "You are not a member of " + group_name + ", so you cannot leave it.");
            return;
        }

        groups[group_name].erase(client_name);
        sendMessage(client_socket, "You left the group " + group_name + ".");

        if (groups[group_name].empty())
        {
            groups.erase(group_name);
            sendMessage(client_socket, "Since no members remain, the group " + group_name + " has been deleted.");
        }
    }

    void exitChat(const string &username)
    {
        lock_guard<mutex> lock(mtx);
        clients.erase(username);
    }
};

class Middleware : public Users, public Chat
{
protected:
    string Authenticate(int client_socket)
    {
        char buffer[BUFF_SIZE];

        sendMessage(client_socket, "Enter username : ");
        int bytes_received = recv(client_socket, buffer, BUFF_SIZE, 0);
        string username(buffer, bytes_received);

        sendMessage(client_socket, "Enter password : ");
        bytes_received = recv(client_socket, buffer, BUFF_SIZE, 0);
        string password(buffer, bytes_received);

        {
            lock_guard<mutex> lock(mtx);
            if (username.empty() || password.empty())
            {
                sendMessage(client_socket, "Username and password cannot be empty.");
                return "";
            }

            if (checkCredentials(username, password) == false)
            {
                return "";
            }

            if (clients.find(username) != clients.end())
            {
                return "Error: You are already logged in from another device.";
            }

            clients[username] = client_socket;
        }

        return username;
    }
};

class RequestHandler : public Middleware
{
protected:
    void requestHandler(int client_socket)
    {
        const string username = Authenticate(client_socket);
        if (username == "")
        {
            sendMessage(client_socket, "Authentication failed.");
            return;
        } else if(username.starts_with("Error")){
            sendMessage(client_socket, "Authentication failed due to\n" + username + "\n");
            return;
        }
        // cout << username << " connected" << endl;
        Logger::log(username + " connected");

        sendMessage(client_socket, "Welcome to the server.");
        broadcastMessage(client_socket, username + " has joined the chat.");

        char buffer[BUFF_SIZE];

        while (true)
        {
            memset(buffer, 0, BUFF_SIZE);

            int bytes_received = recv(client_socket, buffer, BUFF_SIZE, 0);
            if (bytes_received < 0)
            {
                // cerr << username << " disconnected" << endl;
                Logger::error(username + " disconnected");

                close(client_socket);
                return;
            }

            string message(buffer, bytes_received);

            vector<string> words = extractWords(message);

            if (words.size() < 1)
            {
                sendMessage(client_socket, "Invalid request: Empty command received.");
                continue;
            }

            if (words[0] == MSG && words.size() >= 3)
            {
                if (!sendMessage(words[1], "[" + username + "]: " + words[2]))
                {
                    sendMessage(client_socket, "Error: User '" + words[1] + "' is not connected.");
                }
            }
            else if (words[0] == GROUP_MSG && words.size() >= 3)
            {
                // sendGroupMessage(client_socket, "[Group " + words[1] + "]: " + words[2], words[1]);
                sendGroupMessage(client_socket, words[2], words[1]);
            }
            else if (words[0] == BROADCAST_MSG && words.size() >= 2)
            {
                broadcastMessage(client_socket, "[" + username + "]: " + words[1]);
            }
            else if (words[0] == CREATE_GRP && words.size() >= 2)
            {
                createGroup(client_socket, username, words[1]);
            }
            else if (words[0] == JOIN_GRP && words.size() >= 2)
            {
                joinGroup(client_socket, username, words[1]);
            }
            else if (words[0] == LEAVE_GRP && words.size() >= 2)
            {
                leaveGroup(client_socket, username, words[1]);
            }
            else if (words[0] == EXIT)
            {
                exitChat(username);
                // cout << username << " disconnected" << endl;
                Logger::log(username + " disconnected");

                close(client_socket);
                return;
            }
            else
            {
                sendMessage(client_socket, "Invalid request: Please enter a valid command.");
            }
        }
    }
};

class Server : public RequestHandler
{
private:
    string HOST;
    int PORT;
    int server_socket;

public:
    Server(const string &host = "127.0.0.1", int port = 12345)
        : HOST(host), PORT(port)
    {

        this->server_socket = socket(AF_INET, SOCK_STREAM, 0);

        if (this->server_socket == -1)
        {
            throw runtime_error("Failed to create socket");
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(PORT);
        addr.sin_addr.s_addr = inet_addr(HOST.c_str());

        if (::bind(server_socket, (struct sockaddr *)&addr, sizeof(addr)) == -1)
        {
            throw runtime_error("Failed to bind socket");
        }

        if (listen(server_socket, 5) == -1)
        {
            throw runtime_error("Failed to listen on socket");
        }
    }

    void start()
    {
        // cout << "Server started\n";
        Logger::log("Server started");

        try
        {
            while (true)
            {
                int client_socket = accept(server_socket, nullptr, nullptr);

                if (client_socket == -1)
                {
                    // cerr << "Failed to accept client connection" << endl;
                    Logger::error("Failed to accept client connection");

                    continue;
                }

                thread(&Server::requestHandler, this, client_socket).detach();
            }
        }
        catch (const exception &e)
        {
            // cerr << e.what() << endl;
            Logger::error("Server error: " + string(e.what()));

            close(server_socket);
        }
    }
};

int main()
{
    try
    {
        Server server("127.0.0.1", 12345);
        server.start();
    }
    catch (const exception &e)
    {
        // cerr << "Server error: " << e.what() << endl;
        Logger::error("Server error: " + string(e.what()));
    }

    return 0;
}