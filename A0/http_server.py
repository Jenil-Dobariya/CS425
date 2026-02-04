# credits : https://medium.com/@zudheer/building-a-simple-http-server-in-python-be3def21daa0

import sys
import os
import mimetypes
import socket
import threading
import datetime

port = sys.argv[1]
directory_path = sys.argv[2]

NOT_FOUND_PATH = './404.html'

class MyServer:
    def __init__(self, host="127.0.0.1", port=8080, directory=None):
        self.HOST = host
        self.PORT = port
        self.directory = directory
        self.server_socket = socket.create_server((self.HOST, self.PORT), reuse_port=True)

    def start(self):
        try:
            while True:
                client_socket, client_address = self.server_socket.accept()
                thread = threading.Thread(target=self.requestHandler, args=(client_socket, client_address), daemon=True)
                thread.start()
        except KeyboardInterrupt:
            print("\nShutting down the server due to Keyboard Interrupt")
            self.server_socket.close()

    def requestHandler(self, client_socket, client_address):
        request_line = client_socket.recv(1024).decode()
        request_content = request_line.split('\r\n')
        headers = {}
        for i, content in enumerate(request_content):
            if i == 0:
                request_type, url, http_version = content.split(' ')
            elif i == len(request_content) - 1:
                body = content
            elif content and ':' in content:
                key, val = content.split(': ')
                headers[key] = val

        url = url.strip()

        if request_type == "GET":
            if url.endswith('/'):
                response = self.list_files(url, http_version)
            else:
                response = self.get_file(url, http_version)
        
        client_socket.sendall(response)
        client_socket.close()

    def get_file(self, url, http_version):
        filepath = self.directory + url
        if os.path.exists(filepath):
            content_type, _ = mimetypes.guess_type(url)

            if content_type is None:
                content_type = 'application/octet-stream'

            with open(filepath, 'rb') as file:
                content  = file.read()

            response_headers = [
                f"{http_version} 200 OK",
                f"Content-Type: {content_type}",
                f"Content-Length: {len(content)}",
                "Connection: close",
                "",
            ]

            print(f'[{datetime.datetime.now()}] [{self.HOST}:{self.PORT}] "GET {url} {http_version}" 200')
        else:
            with open(NOT_FOUND_PATH, 'rb') as file:
                content  = file.read()
                
            response_headers = [
                f"{http_version} 404 Not Found",
                f"Content-Type: 'text/html'",
                f"Content-Length: {len(content)}",
                "Connection: close",
                "", 
            ]

            print(f'[{datetime.datetime.now()}] [{self.HOST}:{self.PORT}] "GET {url} {http_version}" 404')

        response = "\r\n".join(response_headers) + "\r\n"
        response = response.encode()
        response += content
        
        return response

    def list_files(self, url, http_version):
        dirpath = self.directory + url
        files = os.listdir(dirpath)

        content = "<html><body><h1>Directory Listing</h1><ul>"

        for file in files:
            content += f'<li>{file}</li>'

        content += "</ul></body></html>"
        content = content.encode()

        response_headers = [
            f"{http_version} 200 OK",
            f"Content-Type: 'text/html'",
            f"Content-Length: {len(content)}",
            "Connection: close",
            "",
        ]

        print(f'[{datetime.datetime.now()}] [{self.HOST}:{self.PORT}] "GET {url} {http_version}" 200')

        response = "\r\n".join(response_headers) + "\r\n"
        response = response.encode()
        response += content
        
        return response

server = MyServer(port=int(port), directory=directory_path)
server.start()