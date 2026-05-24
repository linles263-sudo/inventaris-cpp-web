#include <iostream>
#include <vector>
#include <string>
#include <fstream>
#include <algorithm> // WAJIB buat remove_if
#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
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

void loadDariFile() {
    ifstream file("data.txt");
    if (!file.is_open()) return;

    daftarBarang.clear();
    Barang b;
    while (file >> b.id >> b.nama >> b.stok >> b.harga) {
        daftarBarang.push_back(b);
        if (b.id >= idCounter) idCounter = b.id + 1;
    }
    file.close();
}

void simpanKeFile() {
    ofstream file("data.txt");
    for (auto& b : daftarBarang) {
        file << b.id << " << b.nama << " << b.stok << " << b.harga << "\n";
    }
    file.close();
}

void parseForm(const string& body, string& nama, int& stok, double& harga) {
    // parse sederhana: nama=xxx&stok=yyy&harga=zzz
    size_t p1 = body.find("nama=");
    size_t p2 = body.find("&stok=");
    size_t p3 = body.find("&harga=");

    if (p1!= string::npos && p2!= string::npos && p3!= string::npos) {
        nama = body.substr(p1 + 5, p2 - (p1 + 5));
        stok = stoi(body.substr(p2 + 6, p3 - (p2 + 6)));
        harga = stod(body.substr(p3 + 7));
    }
}

string halamanUtama() {
    string html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Inventaris</title>";
    html += "<style>body{font-family:Arial;margin:40px}table{border-collapse:collapse;width:100%}th,td{border:1px solid #ddd;padding:12px;text-align:left}th{background:#4CAF50;color:white}input,button{padding:8px;margin:5px}</style>";
    html += "</head><body><h1>Inventaris Barang</h1>";

    html += "<h2>Tambah Barang</h2>";
    html += "<form method='POST' action='/tambah'>";
    html += "Nama: <input type='text' name='nama' required>";
    html += "Stok: <input type='number' name='stok' required>";
    html += "Harga: <input type='number' step='0.01' name='harga' required>";
    html += "<button type='submit'>Tambah</button></form>";

    html += "<h2>Daftar Barang</h2><table><tr><th>ID</th><th>Nama</th><th>Stok</th><th>Harga</th><th>Aksi</th></tr>";
    for (auto& b : daftarBarang) {
        html += "<tr><td>" + to_string(b.id) + "</td><td>" + b.nama + "</td><td>" + to_string(b.stok) + "</td><td>" + to_string(b.harga) + "</td>";
        html += "<td><a href='/hapus?id=" + to_string(b.id) + "'>Hapus</a></td></tr>";
    }
    html += "</table></body></html>";
    return html;
}

void kirimResponse(int sock, const string& status, const string& body) {
    string res = "HTTP/1.1 " + status + "\r\nContent-Type: text/html\r\nContent-Length: " + to_string(body.length()) + "\r\n\r\n" + body;
    send(sock, res.c_str(), res.length(), 0);
}

int main() {
    loadDariFile();

    const char* portEnv = getenv("PORT");
    int PORT = portEnv? atoi(portEnv) : 8080;

    #ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);
    #endif

    int serverSock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);

    bind(serverSock, (sockaddr*)&serverAddr, sizeof(serverAddr));
    listen(serverSock, 10);

    cout << "Server jalan di port " << PORT << endl;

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
                daftarBarang.erase(
                    remove_if(daftarBarang.begin(), daftarBarang.end(),
                              [id](Barang& b){ return b.id == id; }),
                    daftarBarang.end()
                );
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

    #ifdef _WIN32
    closesocket(serverSock);
    WSACleanup();
    #endif

    return 0;
}
