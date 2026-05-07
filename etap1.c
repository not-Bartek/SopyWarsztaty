#include <stdio.h>      // Standardowe wejście/wyjście
#include <stdlib.h>     // Funkcje pomocnicze (np. atoi)
#include <string.h>     // Obsługa ciągów znaków
#include <unistd.h>     // Funkcje systemowe (np. close)
#include <arpa/inet.h>  // Struktury i funkcje sieciowe (sockaddr_in, socket)
#include <sys/socket.h> // Główna biblioteka gniazd

int main(int argc, char *argv[]) {
    // Sprawdzamy, czy podano port jako argument 
    if (argc != 2) {
        fprintf(stderr, "Użycie: %s <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // 1. Zamiana portu ze stringa na liczbę
    int port = atoi(argv[1]);

    // 2. Tworzenie gniazda (socket)
    // AF_INET: IPv4, SOCK_STREAM: TCP
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("Błąd socket");
        return EXIT_FAILURE;
    }

    // Opcjonalne: Ustawienie SO_REUSEADDR, aby móc szybko restartować serwer na tym samym porcie
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // 3. Konfiguracja adresu serwera
    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;         // IPv4
    server_addr.sin_addr.s_addr = INADDR_ANY; // Słuchaj na wszystkich interfejsach
    server_addr.sin_port = htons(port);       // Konwersja portu na format sieciowy (Big Endian)

    // 4. Bindowanie (przypisanie portu do gniazda)
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Błąd bind");
        close(server_fd);
        return EXIT_FAILURE;
    }

    // 5. Nasłuchiwanie (tworzenie kolejki dla nadchodzących połączeń)
    if (listen(server_fd, 1) < 0) {
        perror("Błąd listen");
        close(server_fd);
        return EXIT_FAILURE;
    }

    // 6. Akceptowanie połączenia 
    // Funkcja accept blokuje program do momentu, aż klient się połączy
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    int client_fd = accept(server_fd, (struct sockaddr *)&client_addr, &client_len);

    if (client_fd < 0) {
        perror("Błąd accept");
        close(server_fd);
        return EXIT_FAILURE;
    }

    // 7. Komunikat i sprzątanie 
    printf("Klient połączony\n");

    // Zamykamy gniazdo klienta i serwera przed końcem programu
    close(client_fd);
    close(server_fd);

    return EXIT_SUCCESS;
}