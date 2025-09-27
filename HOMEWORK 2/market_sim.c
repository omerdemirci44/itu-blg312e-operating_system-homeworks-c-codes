#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>

#define MAX_PRODUCTS 10
#define MAX_REQUESTS 100

typedef struct {
    int customer_id;
    int product_id;
    int quantity;
    int group_id;
    int will_purchase;
} ProductRequest;

typedef struct {
    int stock;
    pthread_mutex_t mutex;
} Product;

int num_customers;
int num_products;
int reservation_timeout_ms;
int max_concurrent_payments;
int initial_stock[MAX_PRODUCTS];

Product products[MAX_PRODUCTS];
ProductRequest requests[MAX_REQUESTS];
int total_requests = 0;

pthread_mutex_t payment_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t payment_cond = PTHREAD_COND_INITIALIZER;
int current_payment_count = 0;

pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;

void log_event(const char *msg) {
    pthread_mutex_lock(&log_mutex);
    FILE *log_file = fopen("log.txt", "a");
    if (log_file) {
        struct timeval tv;
        gettimeofday(&tv, NULL);
        fprintf(log_file, "[%ld.%06ld] %s\n", tv.tv_sec, tv.tv_usec, msg);
        fclose(log_file);
    }
    pthread_mutex_unlock(&log_mutex);
}

long long time_diff_ms(struct timeval start, struct timeval end) {
    return (end.tv_sec - start.tv_sec) * 1000LL + (end.tv_usec - start.tv_usec) / 1000;
}

void *handle_request(void *arg) {
    ProductRequest *req = (ProductRequest *)arg;
    char msg[256];
    struct timeval start_time;
    gettimeofday(&start_time, NULL);

    pthread_mutex_lock(&products[req->product_id].mutex);
    if (products[req->product_id].stock >= req->quantity) {
        products[req->product_id].stock -= req->quantity;
        snprintf(msg, sizeof(msg), "Customer %d added Product %d (qty: %d) to cart | Remaining stock: %d",
                 req->customer_id, req->product_id, req->quantity, products[req->product_id].stock);
        log_event(msg);
        pthread_mutex_unlock(&products[req->product_id].mutex);
    } else {
        snprintf(msg, sizeof(msg), "Customer %d FAILED to add Product %d (qty: %d) to cart | Insufficient stock: %d",
                 req->customer_id, req->product_id, req->quantity, products[req->product_id].stock);
        log_event(msg);
        pthread_mutex_unlock(&products[req->product_id].mutex);
        return NULL;
    }

    req->will_purchase = rand() % 2;

    if (req->will_purchase) {
        snprintf(msg, sizeof(msg), "Customer %d DECIDED to PURCHASE Product %d (qty: %d)",
                 req->customer_id, req->product_id, req->quantity);
        log_event(msg);

        struct timeval now;
        long long elapsed = 0;

        pthread_mutex_lock(&payment_mutex);
        while (current_payment_count >= max_concurrent_payments) {
            gettimeofday(&now, NULL);
            elapsed = time_diff_ms(start_time, now);
            if (elapsed >= reservation_timeout_ms) {
                snprintf(msg, sizeof(msg), "Customer %d TIMED OUT waiting for payment slot | Returning Product %d (qty: %d)",
                         req->customer_id, req->product_id, req->quantity);
                log_event(msg);
                pthread_mutex_lock(&products[req->product_id].mutex);
                products[req->product_id].stock += req->quantity;
                pthread_mutex_unlock(&products[req->product_id].mutex);
                pthread_mutex_unlock(&payment_mutex);
                return NULL;
            }
            pthread_cond_wait(&payment_cond, &payment_mutex);
        }

        current_payment_count++;
        pthread_mutex_unlock(&payment_mutex);

        gettimeofday(&now, NULL);
        elapsed = time_diff_ms(start_time, now);
        if (elapsed >= reservation_timeout_ms) {
            snprintf(msg, sizeof(msg), "Customer %d FAILED to purchase Product %d (qty: %d) due to TIMEOUT",
                     req->customer_id, req->product_id, req->quantity);
            log_event(msg);
            pthread_mutex_lock(&products[req->product_id].mutex);
            products[req->product_id].stock += req->quantity;
            pthread_mutex_unlock(&products[req->product_id].mutex);
        } else {
            snprintf(msg, sizeof(msg), "Customer %d SUCCESSFULLY purchased Product %d (qty: %d)",
                     req->customer_id, req->product_id, req->quantity);
            log_event(msg);
        }

        pthread_mutex_lock(&payment_mutex);
        current_payment_count--;
        pthread_cond_signal(&payment_cond);
        pthread_mutex_unlock(&payment_mutex);

    } else {
        snprintf(msg, sizeof(msg), "Customer %d DECIDED NOT to purchase Product %d (qty: %d), waiting for timeout...",
                 req->customer_id, req->product_id, req->quantity);
        log_event(msg);
        usleep(reservation_timeout_ms * 1000);
        snprintf(msg, sizeof(msg), "Customer %d's reservation for Product %d (qty: %d) EXPIRED, stock replenished",
                 req->customer_id, req->product_id, req->quantity);
        log_event(msg);
        pthread_mutex_lock(&products[req->product_id].mutex);
        products[req->product_id].stock += req->quantity;
        pthread_mutex_unlock(&products[req->product_id].mutex);
    }

    return NULL;
}

void parse_input(const char *filename) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("Cannot open input file");
        exit(1);
    }

    char line[256];
    int line_num = 0;
    int current_group = 0;

    while (fgets(line, sizeof(line), file)) {
        if (line[strlen(line)-1] == '\n') line[strlen(line)-1] = '\0';

        if (strlen(line) == 0) {
            current_group++;
            continue;
        }

        if (line_num < 5) {
            if (strncmp(line, "num_customers=", 14) == 0)
                num_customers = atoi(line + 14);
            else if (strncmp(line, "num_products=", 13) == 0)
                num_products = atoi(line + 13);
            else if (strncmp(line, "reservation_timeout_ms=", 23) == 0)
                reservation_timeout_ms = atoi(line + 23);
            else if (strncmp(line, "max_concurrent_payments=", 24) == 0)
                max_concurrent_payments = atoi(line + 24);
            else if (strncmp(line, "initial_stock=", 14) == 0) {
                char *token = strtok(line + 14, ",");
                int i = 0;
                while (token) {
                    initial_stock[i++] = atoi(token);
                    token = strtok(NULL, ",");
                }
            }
            line_num++;
        } else {
            int cid, pid, qty;
            if (sscanf(line, "%d,%d,%d", &cid, &pid, &qty) == 3) {
                requests[total_requests].customer_id = cid;
                requests[total_requests].product_id = pid;
                requests[total_requests].quantity = qty;
                requests[total_requests].group_id = current_group;
                total_requests++;
            }
        }
    }
    fclose(file);
}

int main() {
    srand(time(NULL));
    parse_input("input.txt");

    for (int i = 0; i < num_products; i++) {
        products[i].stock = initial_stock[i];
        pthread_mutex_init(&products[i].mutex, NULL);
    }

    char msg[256];
    snprintf(msg, sizeof(msg), "Initial stock: ");
    for (int i = 0; i < num_products; i++) {
        char tmp[32];
        snprintf(tmp, sizeof(tmp), "Product %d: %d ", i, products[i].stock);
        strcat(msg, tmp);
    }
    log_event(msg);

    pthread_t threads[MAX_REQUESTS];
    int current_group = 0;
    int i = 0;

    while (i < total_requests) {
        int start = i;
        int end = i;

        while (end < total_requests && requests[end].group_id == current_group) {
            pthread_create(&threads[end], NULL, handle_request, (void *)&requests[end]);
            end++;
        }

        for (int j = start; j < end; j++) {
            pthread_join(threads[j], NULL);
        }

        current_group++;
        i = end;
    }

    return 0;
}
