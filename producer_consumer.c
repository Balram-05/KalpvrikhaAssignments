#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>

/* Constraint Constants */
#define MIN_ELEMENTS   1
#define MAX_ELEMENTS   100000
#define MIN_THREADS    1
#define MAX_THREADS    10
#define MIN_CAPACITY   1
#define MAX_CAPACITY   1000

/* Bounded Circular Buffer Structure */
typedef struct {
    int *data;
    int capacity;
    int front;
    int rear;
    int count;

    int total_elements;
    int total_consumed;
    long long total_sum;

    pthread_mutex_t mutex;
    pthread_cond_t not_full;
    pthread_cond_t not_empty;
} CircularBuffer;

/* Argument Structure for Producer Threads */
typedef struct {
    int *input_array;
    int start_index;
    int end_index;
} ProducerArgs;

/* Global Shared Buffer */
CircularBuffer buffer;

/**
 * Initializes the circular buffer, mutex, and condition variables.
 */
void initializeBuffer(int capacity, int total_elements) {
    buffer.data = (int *)malloc(capacity * sizeof(int));
    if (buffer.data == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for buffer.\n");
        exit(EXIT_FAILURE);
    }

    buffer.capacity = capacity;
    buffer.front = 0;
    buffer.rear = 0;
    buffer.count = 0;

    buffer.total_elements = total_elements;
    buffer.total_consumed = 0;
    buffer.total_sum = 0;

    if (pthread_mutex_init(&buffer.mutex, NULL) != 0) {
        fprintf(stderr, "Error: Mutex initialization failed.\n");
        free(buffer.data);
        exit(EXIT_FAILURE);
    }

    if (pthread_cond_init(&buffer.not_full, NULL) != 0) {
        fprintf(stderr, "Error: Condition variable (not_full) initialization failed.\n");
        pthread_mutex_destroy(&buffer.mutex);
        free(buffer.data);
        exit(EXIT_FAILURE);
    }

    if (pthread_cond_init(&buffer.not_empty, NULL) != 0) {
        fprintf(stderr, "Error: Condition variable (not_empty) initialization failed.\n");
        pthread_cond_destroy(&buffer.not_full);
        pthread_mutex_destroy(&buffer.mutex);
        free(buffer.data);
        exit(EXIT_FAILURE);
    }
}

/**
 * Inserts an element into the circular buffer in a thread-safe manner.
 * Blocks if the buffer is currently full.
 */
void insert(int value) {
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == buffer.capacity) {
        pthread_cond_wait(&buffer.not_full, &buffer.mutex);
    }

    buffer.data[buffer.rear] = value;
    buffer.rear = (buffer.rear + 1) % buffer.capacity;
    buffer.count++;

    pthread_cond_signal(&buffer.not_empty);
    pthread_mutex_unlock(&buffer.mutex);
}

/**
 * Removes and returns an element from the circular buffer in a thread-safe manner.
 * Blocks if the buffer is empty and more elements are expected.
 * Returns -1 when all elements have been consumed to signal graceful termination.
 */
int removeElement(void) {
    pthread_mutex_lock(&buffer.mutex);

    while (buffer.count == 0 && buffer.total_consumed < buffer.total_elements) {
        pthread_cond_wait(&buffer.not_empty, &buffer.mutex);
    }

    /* All elements have been consumed; wake any remaining consumers and exit */
    if (buffer.count == 0 && buffer.total_consumed >= buffer.total_elements) {
        pthread_mutex_unlock(&buffer.mutex);
        return -1;
    }

    int value = buffer.data[buffer.front];
    buffer.front = (buffer.front + 1) % buffer.capacity;
    buffer.count--;

    buffer.total_consumed++;
    buffer.total_sum += value;

    /* If this was the last element, broadcast to wake all waiting consumers */
    if (buffer.total_consumed == buffer.total_elements) {
        pthread_cond_broadcast(&buffer.not_empty);
    }

    pthread_cond_signal(&buffer.not_full);
    pthread_mutex_unlock(&buffer.mutex);

    return value;
}

/**
 * Producer thread routine: inserts its assigned slice of input elements.
 */
void *produce(void *arg) {
    ProducerArgs *p_args = (ProducerArgs *)arg;

    for (int i = p_args->start_index; i < p_args->end_index; i++) {
        insert(p_args->input_array[i]);
    }

    return NULL;
}

/**
 * Consumer thread routine: continuously removes elements until all are processed.
 */
void *consume(void *arg) {
    (void)arg; /* Unused parameter */

    while (1) {
        int item = removeElement();
        if (item == -1) {
            break;
        }
    }

    return NULL;
}

/**
 * Destroys synchronization primitives and frees allocated buffer memory.
 */
void destroyBuffer(void) {
    pthread_cond_destroy(&buffer.not_empty);
    pthread_cond_destroy(&buffer.not_full);
    pthread_mutex_destroy(&buffer.mutex);
    free(buffer.data);
    buffer.data = NULL;
}

int main(void) {
    int N, P, C, S;

    /* Read first line: N P C S */
    if (scanf("%d %d %d %d", &N, &P, &C, &S) != 4) {
        fprintf(stderr, "Error: Invalid input format. Expected: N P C S\n");
        return EXIT_FAILURE;
    }

    /* Validate constraints */
    if (N < MIN_ELEMENTS || N > MAX_ELEMENTS) {
        fprintf(stderr, "Error: N must be between %d and %d.\n", MIN_ELEMENTS, MAX_ELEMENTS);
        return EXIT_FAILURE;
    }
    if (P < MIN_THREADS || P > MAX_THREADS) {
        fprintf(stderr, "Error: P must be between %d and %d.\n", MIN_THREADS, MAX_THREADS);
        return EXIT_FAILURE;
    }
    if (C < MIN_THREADS || C > MAX_THREADS) {
        fprintf(stderr, "Error: C must be between %d and %d.\n", MIN_THREADS, MAX_THREADS);
        return EXIT_FAILURE;
    }
    if (S < MIN_CAPACITY || S > MAX_CAPACITY) {
        fprintf(stderr, "Error: S must be between %d and %d.\n", MIN_CAPACITY, MAX_CAPACITY);
        return EXIT_FAILURE;
    }

    /* Allocate and read N positive integers */
    int *elements = (int *)malloc(N * sizeof(int));
    if (elements == NULL) {
        fprintf(stderr, "Error: Failed to allocate memory for input elements.\n");
        return EXIT_FAILURE;
    }

    for (int i = 0; i < N; i++) {
        if (scanf("%d", &elements[i]) != 1 || elements[i] <= 0) {
            fprintf(stderr, "Error: All input elements must be positive integers.\n");
            free(elements);
            return EXIT_FAILURE;
        }
    }

    /* Initialize shared circular buffer */
    initializeBuffer(S, N);

    pthread_t producers[MAX_THREADS];
    pthread_t consumers[MAX_THREADS];
    ProducerArgs p_args[MAX_THREADS];

    /* Partition N elements evenly across P producers */
    int base_chunk = N / P;
    int remainder = N % P;
    int current_index = 0;

    for (int i = 0; i < P; i++) {
        int chunk_size = base_chunk + (i < remainder ? 1 : 0);
        p_args[i].input_array = elements;
        p_args[i].start_index = current_index;
        p_args[i].end_index = current_index + chunk_size;
        current_index += chunk_size;

        if (pthread_create(&producers[i], NULL, produce, &p_args[i]) != 0) {
            fprintf(stderr, "Error: Failed to create producer thread %d.\n", i);
            free(elements);
            destroyBuffer();
            return EXIT_FAILURE;
        }
    }

    /* Create C consumer threads */
    for (int i = 0; i < C; i++) {
        if (pthread_create(&consumers[i], NULL, consume, NULL) != 0) {
            fprintf(stderr, "Error: Failed to create consumer thread %d.\n", i);
            free(elements);
            destroyBuffer();
            return EXIT_FAILURE;
        }
    }

    /* Wait for all producer threads to finish */
    for (int i = 0; i < P; i++) {
        pthread_join(producers[i], NULL);
    }

    /* Wait for all consumer threads to finish */
    for (int i = 0; i < C; i++) {
        pthread_join(consumers[i], NULL);
    }

    /* Print deterministic final output */
    printf("Total elements consumed: %d\n", buffer.total_consumed);
    printf("Sum of elements: %lld\n", buffer.total_sum);

    /* Clean up all resources */
    destroyBuffer();
    free(elements);

    return EXIT_SUCCESS;
}
