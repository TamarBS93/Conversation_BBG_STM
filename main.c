#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>
#include <time.h>
#include <sys/epoll.h>
#include <sys/time.h>
#include <signal.h>
#include <errno.h>

#define UART_DEVICE "/dev/ttyS4"
#define BAUDRATE B115200
#define LOG_FILE "conversation_log.txt"
#define BUF_SIZE 128
#define PING_INTERVAL 5       // seconds between heartbeat pings
#define CONNECTION_TIMEOUT 10 // seconds without a pong before declaring connection

#define PING_MSG "__HEARTBEAT_PING__"
#define PONG_MSG "__HEARTBEAT_PONG__"
#define BBG_NOT_RECEIVING_MSG "__BBG_NOT_RECEIVING__"

/**
 * @brief Appends a single timestamped line to the conversation log file.
 *
 * Opens LOG_FILE in append mode, writes one line containing the current
 * timestamp, the sender label, and the message text, then closes the file
 * immediately. The file is reopened and closed on every call (rather than
 * kept open for the program's whole lifetime) so that each line is flushed
 * to disk right away and isn't lost if the program exits unexpectedly.
 *
 * @param sender  Label identifying who sent the message (e.g. "STM32", "BBG").
 * @param message The message text to log.
 */
void log_message(const char *sender, const char *message)
{
    FILE *log = fopen(LOG_FILE, "a");
    if (log == NULL)
    {
        perror("Failed to open log file");
        return;
    }
    time_t now = time(NULL);
    char timestamp[32];
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", localtime(&now));
    fprintf(log, "[%s] %s: %s\n", timestamp, sender, message);
    fclose(log);
}

/**
 * @brief Opens and configures the UART4 serial connection to the STM32.
 *
 * Opens the given device file, then configures it for raw 8N1 communication
 * at the baud rate defined by BAUDRATE, with no flow control and no local
 * echo/canonical processing. Both tcgetattr() and tcsetattr() are checked
 * explicitly, since a silent failure here would mean every later read/write
 * is operating on a port that was never actually configured correctly - this
 * is effectively our first check that the connection to the STM32 is set up
 * properly. The program exits if the port can't be opened or configured, since
 * nothing else here can function without a working UART connection.
 *
 * @param device Path to the serial device file (e.g. "/dev/ttyS4").
 * @return File descriptor for the opened, configured UART.
 */
int setup_uart(const char *device)
{
    int uart_fd = open(device, O_RDWR | O_NOCTTY);
    if (uart_fd < 0)
    {
        perror("Failed to open UART4");
        exit(1);
    }

    struct termios options;
    if (tcgetattr(uart_fd, &options) != 0)
    {
        perror("Failed to read current UART settings (tcgetattr)");
        close(uart_fd);
        exit(1);
    }

    cfsetispeed(&options, BAUDRATE);
    cfsetospeed(&options, BAUDRATE);

    options.c_cflag |= (CLOCAL | CREAD);
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;
    options.c_cflag &= ~CRTSCTS;

    options.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    options.c_iflag &= ~(IXON | IXOFF | IXANY);
    options.c_oflag &= ~OPOST;

    if (tcsetattr(uart_fd, TCSANOW, &options) != 0)
    {
        perror("Failed to apply UART settings (tcsetattr)");
        close(uart_fd);
        exit(1);
    }

    printf("UART4 (%s) opened and configured successfully.\n", device);

    return uart_fd;
}

/*
 * Set by the signal handler, checked by the main loop. sig_atomic_t is the
 * only type the standard guarantees is safe to read/write from a signal
 * handler without risking a torn/inconsistent value; "volatile" stops the
 * compiler from caching it in a register and missing updates made by a
 * signal that can arrive between any two instructions.
 */
static volatile sig_atomic_t g_terminate_requested = 0;

/**
 * @brief Signal handler for graceful termination.
 *
 * A signal handler is an asynchronous context, same rules as an ISR: it
 * must finish fast and in fixed time, and must never call things like
 * printf() (not async-signal-safe, may allocate, may block on stdio
 * locking). So all it does is raise a flag. The actual shutdown work
 * (closing the fd, printing/logging a goodbye message) happens later, in
 * the main loop, once it notices the flag is set.
 *
 * @param sig Signal number received (unused - both SIGINT and SIGTERM are
 *            treated the same way: request a graceful shutdown).
 */
void handle_signals(int sig) {
    (void)sig;
    g_terminate_requested = 1;
}

/**
 * @brief Entry point.
 *
 * Sets up UART4, then relays messages between the BBG's own terminal
 * (stdin/stdout) and the STM32 over UART4 using epoll() to watch both
 * at once. Every complete message in both directions is logged to
 * LOG_FILE with a timestamp. 
 *  the program exits cleanly on SIGINT/SIGTERM.
 * Also runs a periodic PING/PONG heartbeat: a PING is sent to the STM32
 * every PING_INTERVAL seconds, and if no PONG reply is seen within
 * CONNECTION_TIMEOUT seconds, a "connection lost" warning is printed and
 * logged (with a matching "connection restored" message once pongs resume).
 * PING/PONG traffic itself is never displayed or logged as a regular message.
 */
int main(void)
{
    signal(SIGINT, handle_signals);
    signal(SIGTERM, handle_signals);
    signal(SIGPIPE, SIG_IGN);

    int uart_fd = setup_uart(UART_DEVICE);

    printf("Let's talk to STM32.\n");
    log_message("new run, new conversation", "\n---------------------------------------------");

    char uart_buffer[BUF_SIZE];
    int uart_index = 0;
    char byte;

    // epoll setup: watch both the STM32 UART and our own stdin for input.
    int epoll_fd = epoll_create1(0);
    if (epoll_fd < 0)
    {
        perror("epoll_create1 failed");
        close(uart_fd);
        exit(1);
    }

    struct epoll_event ev;
    ev.events = EPOLLIN;

    ev.data.fd = uart_fd;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, uart_fd, &ev) < 0)
    {
        perror("epoll_ctl failed (uart_fd)");
        close(epoll_fd);
        close(uart_fd);
        exit(1);
    }

    ev.data.fd = STDIN_FILENO;
    if (epoll_ctl(epoll_fd, EPOLL_CTL_ADD, STDIN_FILENO, &ev) < 0)
    {
        perror("epoll_ctl failed (stdin)");
        close(epoll_fd);
        close(uart_fd);
        exit(1);
    }

    #define MAX_EVENTS 2
    struct epoll_event events[MAX_EVENTS];

    time_t last_ping_sent = 0;              // force an immediate first ping
    time_t last_pong_received = time(NULL); // grace period starts at program launch
    int connection_alive = 1;

    // The main loop is normal program flow (not signal-handler context), so
    // this is where we're allowed to check the flag the signal handler set
    // and do the actual graceful-shutdown work: logging, printing, closing fds.
    while (!g_terminate_requested)
    {
        int n_events = epoll_wait(epoll_fd, events, MAX_EVENTS, 1000); // check timers every second even with no traffic
        if (n_events < 0)
        {
            if (errno == EINTR)
            {
                continue; // interrupted by a signal - loop condition re-checks g_terminate_requested
            }
            perror("epoll_wait error");
            break;
        }

        time_t now = time(NULL);

        // Send a heartbeat ping if it's time
        if (now - last_ping_sent >= PING_INTERVAL)
        {
            write(uart_fd, PING_MSG "\r\n", strlen(PING_MSG "\r\n"));
            last_ping_sent = now;
        }

        // Declare the connection lost if too long has passed without a pong
        if (connection_alive && (now - last_pong_received > CONNECTION_TIMEOUT))
        {
            connection_alive = 0;
            fprintf(stderr, "WARNING: lost connection to STM32 (no response for %d seconds).\n", CONNECTION_TIMEOUT);
            log_message("system message", "WARNING: lost connection to STM32 (heartbeat timeout)");

            // Tell the STM32 directly - it may still be receiving fine, but its own
            // replies (including PONG) clearly aren't reaching us.
            write(uart_fd, BBG_NOT_RECEIVING_MSG "\r\n", strlen(BBG_NOT_RECEIVING_MSG "\r\n"));
        }

        for (int i = 0; i < n_events; i++)
        {
            // Incoming from STM32
            if (events[i].data.fd == uart_fd)
            {
                int n = read(uart_fd, &byte, 1);
                if (n < 0)
                {
                    if (errno == EINTR) continue;
                    perror("UART read error - check the connection to the STM32");
                    goto shutdown;
                }
                else if (n == 0)
                {
                    fprintf(stderr, "UART read returned 0 bytes - check the STM32 connection.\n");
                    continue;
                }

                if (byte == '\r' || byte == '\n')
                {
                    if (uart_index > 0)
                    {
                        uart_buffer[uart_index] = '\0';

                        if (strcmp(uart_buffer, PONG_MSG) == 0)
                        {
                            last_pong_received = now;
                            if (!connection_alive)
                            {
                                connection_alive = 1;
                                printf("Connection to STM32 restored.\n");
                                log_message("system message", "connection to STM32 restored");
                            }
                        }
                        else
                        {
                            printf("[STM32]: %s\n", uart_buffer);
                            log_message("STM32", uart_buffer);
                        }

                        uart_index = 0;
                    }
                }
                else if (uart_index < BUF_SIZE - 1)
                {
                    uart_buffer[uart_index++] = byte;
                }
            }
            // Typed on the BBG's own terminal
            else if (events[i].data.fd == STDIN_FILENO)
            {
                char line[BUF_SIZE];
                if (fgets(line, sizeof(line), stdin) != NULL)
                {
                    line[strcspn(line, "\r\n")] = '\0';

                    if (strlen(line) > 0)
                    {
                        char out_line[BUF_SIZE + 2];
                        snprintf(out_line, sizeof(out_line), "%s\r\n", line);

                        ssize_t bytes_written = write(uart_fd, out_line, strlen(out_line));
                        if (bytes_written < 0)
                        {
                            perror("UART write error - failed to send message to STM32");
                        }
                        else if ((size_t)bytes_written != strlen(out_line))
                        {
                            fprintf(stderr, "Warning: only sent %zd of %zu bytes to STM32.\n",
                                    bytes_written, strlen(out_line));
                        }

                        log_message("BBG", line);
                    }
                }
            }
        }
    }

shutdown:
    // Graceful shutdown lives here, in normal program flow - not in the
    // signal handler. By the time we get here we know a shutdown was
    // requested (Ctrl+C / systemctl stop) or a fatal error occurred.
    printf("Shutting down.\n");
    log_message("end of conversation, goodbye!", "\n");
    close(epoll_fd);
    close(uart_fd);
    return 0;
}