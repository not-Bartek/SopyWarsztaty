#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/epoll.h> // Biblioteka do obsługi epoll 
#include <errno.h>

#define MAX_EVENTS 10  // Maksymalna liczba zdarzeń obsługiwanych naraz
#define BUFFER_SIZE 1024

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Użycie: %s <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    int port = atoi(argv[1]);

    // --- PRZYGOTOWANIE GNIAZDA SERWERA (analogicznie do Etapu 1) ---
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) { perror("socket"); return EXIT_FAILURE; }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in server_addr = {
        .sin_family = AF_INET,
        .sin_addr.s_addr = INADDR_ANY,
        .sin_port = htons(port)
    };

    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind"); return EXIT_FAILURE;
    }

    if (listen(server_fd, 10) < 0) {
        perror("listen"); return EXIT_FAILURE;
    }

    // --- KONFIGURACJA EPOLL  ---

    // 1. Tworzymy instancję epoll
    int epoll_fd = epoll_create1(0);
    if (epoll_fd == -1) { perror("epoll_create1"); return EXIT_FAILURE; }

    // 2. Dodajemy gniazdo serwera do epoll, aby wiedzieć, kiedy ktoś chce się połączyć
    struct epoll_event event;
    event.events = EPOLLIN;     // Interesują nas dane przychodzące (nowe połączenie)
    event.data.fd = server_fd;  // Przypisujemy deskryptor serwera

    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, server_fd, &event) == -1) {
        perror("epoll_ctl: server_fd");
        return EXIT_FAILURE;
    }

    struct epoll_event events[MAX_EVENTS]; // Tablica na zdarzenia, które wystąpiły

    printf("Serwer uruchomiony, czekam na klientów...\n");

    // --- GŁÓWNA PĘTLA SERWERA [cite: 24] ---
    while (1) {
        // Czekamy na zdarzenia (blokuje do momentu wystąpienia zdarzenia)
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1) { perror("epoll_wait"); break; }

        for (int i = 0; i < nfds; i++) {
            // PRZYPADEK A: Nowe połączenie na gnieździe serwera
            if (events[i].data.fd == server_fd) {
                int client_fd = accept(server_fd, NULL, NULL);
                if (client_fd == -1) { perror("accept"); continue; }

                // Wysyłamy powitanie 
                char *welcome_msg = "Welcome, elector!\n";
                send(client_fd, welcome_msg, strlen(welcome_msg), 0);

                // Rejestrujemy nowego klienta w epoll, aby nasłuchiwać jego wiadomości
                event.events = EPOLLIN; 
                event.data.fd = client_fd;
                if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, client_fd, &event) == -1) {
                    perror("epoll_ctl: client_fd");
                    close(client_fd);
                }
            } 
            // PRZYPADEK B: Istniejący klient przysłał dane
            else {
                int fd = events[i].data.fd;
                char buffer[BUFFER_SIZE];
                ssize_t bytes_read = recv(fd, buffer, sizeof(buffer) - 1, 0);

                if (bytes_read <= 0) {
                    // Klient się rozłączył lub wystąpił błąd 
                    epoll_ctl(epoll_fd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                } else {
                    // Wypisujemy wiadomość klienta na stdout 
                    buffer[bytes_read] = '\0';
                    printf("%s", buffer);
                    fflush(stdout); // Wymuszenie wypisania (przydatne przy netcacie)
                }
            }
        }
    }

    close(server_fd);
    close(epoll_fd);
    return 0;
}