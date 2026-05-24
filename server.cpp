#include <iostream>
#include <string>
#include <cstring>
#include <vector>
#include <sstream>
#include <fstream>
#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <unistd.h>
    #include <stdlib.h>
#endif

using namespace std;

struct Barang {
    int id;
    string nama;
    int stok;
    double harga;
};

vector<Barang> daftarBarang;
int idCounter = 1;

// File I/O
void simpanKeFile() {
    ofstream file("inventaris.txt");
    for (auto& b : daftarBarang) {
        file << b.id << "|" << b.nama << "|" << b.stok << "|" << b.harga << "\n";
    }
}

void bacaDariFile() {
    ifstream file("inventaris.txt");
    string line;
    while (getline(file, line)) {
        if (line.empty()) continue;
        Barang b;
        size_t p1 = line.find("|");
        size_t p2 = line.find("|", p1 + 1);
        size_t p3 = line.find("|", p2 + 1);
        b.id = stoi(line.substr(0, p1));
        b.nama = line.substr(p1 + 1, p2 - p1 - 1);
        b.stok = stoi(line.substr(p2 + 1, p3 - p2 - 1));
        b.harga = stod(line.substr(p3 + 1));
        daftarBarang.push_back(b);
        idCounter = max(idCounter, b.id + 1);
    }
}

// HTML escape sederhana
string escapeHTML(string s) {
    string out;
    for (char c : s) {
        if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else out += c;
    }
    return out;
}

// Kirim response
void kirimResponse(int sock, string status, string body) {
    string header = "HTTP/1.1 " + status + "\r\nContent-Type: text/html; charset=UTF-8\r\nContent-Length: " +
                    to_string(body.length()) + "\r\nConnection: close\r\n\r\n";
    string response = header + body;
    send(sock, response.c_str(), response.length(), 0);
}

// Halaman utama + form + tabel
string halamanUtama() {
    string html = R"(
    <!DOCTYPE html>
    <html>
    <head>
        <title>Inventaris Web C++</title>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1">
        <style>
            body { font-family: Arial, sans-serif; background: #f4f4f4; margin:0; padding:20px; }
          .container { max-width: 800px; margin:auto; background:white; padding:20px; border-radius:8px; box-shadow:0 2px 5px rgba(0,0,0,0.1); }
            h2 { color:#333; }
            input, button { padding:10px; margin:5px 0; width:100%; box-sizing:border-box; }
            button { background:#28a745; color:white; border:none; cursor:pointer; border-radius:4px; }
            button.delete { background:#dc3545; }
            table { width:100%; border-collapse:collapse; margin-top:20px; }
            th, td { border:1px solid #ddd; padding:10px; text-align:left; }
            th { background:#28a745; color:white; }
           .actions a { margin-right:10px; text-decoration:none; color:#007bff; }
        </style>
    </head>
    <body>
    <div class="container">
        <h2>📦 Aplikasi Inventaris C++ Web</h2>
        <form method="POST" action="/tambah">
            <input type="text" name="nama" placeholder="Nama Barang" required>
            <input type="number" name="stok" placeholder="Stok" min="0" required>
            <input type="number" name="harga" placeholder="Harga" min="0" step="100" required>
            <button type="submit">Tambah Barang</button>
        </form>

        <h3>Daftar Barang</h3>
        <table>
            <tr><th>ID</th><th>Nama</th><th>Stok</th><th>Harga</th><th>Aksi</th></tr>
    )";

    for (auto& b : daftarBarang) {
        html += "<tr><td>" + to_string(b.id) + "</td><td>" + escapeHTML(b.nama) + "</td><td>" +
                to_string(b.stok) + "</td><td>Rp " + to_string((int)b.harga) + "</td>";
        html += "<td class='actions'><a href='/hapus?id=" + to_string(b.id) + "'>Hapus</a></td></tr>";
    }

    html += "</table></div></body></html>";
    return html;
}

// Parse form data x-www-form-urlencoded
void parseForm(string body, string& nama, int& stok, double& harga) {
    stringstream ss(body);
    string item;
    while (getline(ss, item, '&')) {
        if (item.find("nama=") == 0) nama = item.substr(5);
        if (item.find("stok=") == 0) stok = stoi(item.substr(5));
        if (item.find("harga=") == 0) harga = stod(item.substr(6));
    }
    // Decode + jadi spasi
    for (char& c : nama) if (c == '+') c = ' ';
}

int main() {
    bacaDariFile();

    #ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
    #endif

    int port = 8080;
    char* envPort = getenv("PORT");
    if (envPort) port = atoi(envPort); // Render pakai env PORT

    int serverSock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    bind(serverSock, (sockaddr*)&addr, sizeof(addr));
    listen(serverSock, 10);

    cout << "Server jalan di port " << port << endl;

    while (true) {
        int clientSock = accept(serverSock, NULL, NULL);
        char buffer[4096] = {0};
        recv(clientSock, buffer, 4096, 0);
        string req(buffer);

        if (req.find("GET / ") == 0) {
            kirimResponse(clientSock, "200 OK", halamanUtama());
        }
        else if (req.find("POST /tambah") == 0) {
            size_t pos = req.find("\r\n\r\n");
            if (pos!= string::npos) {
                string body = req.substr(pos + 4);
                string nama;
                int stok;
                double harga;
                parseForm(body, nama, stok, harga);
                daftarBarang.push_back({idCounter++, nama, stok, harga});
                simpanKeFile();
            }
            string redirect = "HTTP/1.1 302 Found\r\nLocation: /\r\n\r\n";
            send(clientSock, redirect.c_str(), redirect.length(), 0);
        }
        else if (req.find("GET /hapus") == 0) {
            size_t pos = req.find("id=");
            if (pos!= string::npos) {
                int id = stoi(req.substr(pos + 3));
                daftarBarang.erase(remove_if(daftarBarang.begin(), daftarBarang.end(),
                    [id](Barang& b){ return b.id == id; }), daftarBarang.end());
                simpanKeFile();
            }
            string redirect = "HTTP/1.1 302 Found\r\nLocation: /\r\n\r\n";
            send(clientSock, redirect.c_str(), redirect.length(), 0);
        }
        else {
            kirimResponse(clientSock, "404 Not Found", "<h1>404 Not Found</h1>");
        }

        #ifdef _WIN32
        closesocket(clientSock);
        #else
        close(clientSock);
        #endif
    }
}
