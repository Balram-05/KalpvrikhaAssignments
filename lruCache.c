#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INITIAL_SIZE 16
#define DATA_SIZE 100

// Doubly linked list node. The head stores the Most Recently Used (MRU) node, while the tail stores the Least Recently Used (LRU) node.
typedef struct Node {
    int key;
    char data[DATA_SIZE];
    struct Node *prev;
    struct Node *next;
} Node;

// HashMap entry that maps a key to its corresponding cache node. Separate chaining is used to handle hash collisions.
typedef struct HashMap {
    int key;
    Node *node;
    struct HashMap *next;
} HashMap;

// Main cache structure containing both the HashMap and Doubly Linked List.
typedef struct Cache {
    int capacity;
    int count;

    Node *head;
    Node *tail;

    HashMap **map;
    int mapSize;
    int mapCount;
} Cache;

// Calculate the bucket index for a given key. Handles negative keys as well.
int hash(int key, int size) {
    return ((key % size) + size) % size;
}

// Search the HashMap and return the node associated with the given key.
Node *search(Cache *cache, int key) {

    int index = hash(key, cache->mapSize);
    HashMap *temp = cache->map[index];

    while (temp != NULL) {

        if (temp->key == key)
            return temp->node;

        temp = temp->next;
    }
    return NULL;
}

// Insert a new key-node mapping into the HashMap.
int insertMap(Cache *cache, int key, Node *node) {

    int index = hash(key, cache->mapSize);
    HashMap *entry = malloc(sizeof(HashMap));

    if (entry == NULL)
        return 0;

    entry->key = key;
    entry->node = node;

    entry->next = cache->map[index];
    cache->map[index] = entry;

    cache->mapCount++;
    return 1;
}

// Remove a key-node mapping from the HashMap.
void deleteMap(Cache *cache, int key) {

    int index = hash(key, cache->mapSize);

    HashMap *temp = cache->map[index];
    HashMap *prev = NULL;

    while (temp != NULL) {
        if (temp->key == key) {

            if (prev == NULL)
                cache->map[index] = temp->next;
            else
                prev->next = temp->next;

            free(temp);
            cache->mapCount--;

            return;
        }
        prev = temp;
        temp = temp->next;
    }
}

// Resize the HashMap by doubling its bucket count. Redistribute existing entries using their new hash indexes. Existing cache nodes are not recreated.
int resizeMap(Cache *cache) {

    int newSize = cache->mapSize * 2;
    HashMap **newMap = calloc(newSize, sizeof(HashMap *));

    if (newMap == NULL)
        return 0;

    for (int i = 0; i < cache->mapSize; i++) {
        HashMap *temp = cache->map[i];

        while (temp != NULL) {
            HashMap *next = temp->next;

            int index = hash(temp->key, newSize);

            temp->next = newMap[index];
            newMap[index] = temp;
            temp = next;
        }
    }
    free(cache->map);

    cache->map = newMap;
    cache->mapSize = newSize;

    return 1;
}

// Move an accessed or updated node to the front (MRU position).
void moveToFront(Cache *cache, Node *node) {

    if (node == cache->head)
        return;

    // Remove node from current position
    if (node->prev != NULL)
        node->prev->next = node->next;

    if (node->next != NULL)
        node->next->prev = node->prev;

    // Update tail if required
    if (node == cache->tail)
        cache->tail = node->prev;

    // Insert node at front
    node->prev = NULL;
    node->next = cache->head;

    if (cache->head != NULL)
        cache->head->prev = node;

    cache->head = node;

    if (cache->tail == NULL)
        cache->tail = node;
}

// Create and initialize the cache, including its HashMap bucket array.
Cache *createCache(int capacity) {

    if (capacity <= 0) {
        printf("Invalid cache capacity\n");
        return NULL;
    }

    Cache *cache = malloc(sizeof(Cache));

    if (cache == NULL)
        return NULL;

    cache->capacity = capacity;
    cache->count = 0;

    cache->head = NULL;
    cache->tail = NULL;

    cache->mapSize = INITIAL_SIZE;
    cache->mapCount = 0;

    cache->map = calloc(cache->mapSize, sizeof(HashMap *));

    if (cache->map == NULL) {
        free(cache);
        return NULL;
    }
    return cache;
}

// Retrieve a value using the HashMap. If found, move its node to the MRU position. Return NULL if the key does not exist.
char *get(Cache *cache, int key) {

    Node *node = search(cache, key);

    if (node == NULL)
        return NULL;

    moveToFront(cache, node);

    return node->data;
}

// Insert a new key-value pair or update an existing one.
int put(Cache *cache, int key, const char *data) {

    if (data == NULL || strlen(data) >= DATA_SIZE)
        return 0;

    // Check if key already exists
    Node *node = search(cache, key);

    // If key exists, update its value and mark it as MRU.
    if (node != NULL) {
        strcpy(node->data, data);
        moveToFront(cache, node);
        return 1;
    }

    // Resize HashMap if load factor exceeds 0.75
    if ((cache->mapCount + 1) * 4 > cache->mapSize * 3) {

        if (!resizeMap(cache))
            return 0;
    }

    // Create new node
    node = malloc(sizeof(Node));

    if (node == NULL)
        return 0;

    node->key = key;
    strcpy(node->data, data);

    node->prev = NULL;
    node->next = NULL;

    // Insert the new key-node mapping into the HashMap.
    if (!insertMap(cache, key, node)) {
        free(node);
        return 0;
    }

    // If the cache is full, remove the LRU node from both structures.
    if (cache->count == cache->capacity) {

        Node *lru = cache->tail;
        deleteMap(cache, lru->key);
        cache->tail = lru->prev;

        if (cache->tail != NULL)
            cache->tail->next = NULL;
        else
            cache->head = NULL;

        free(lru);
        cache->count--;
    }

    // Insert the new node at the front (MRU position).
    node->next = cache->head;

    if (cache->head != NULL)
        cache->head->prev = node;

    cache->head = node;

    if (cache->tail == NULL)
        cache->tail = node;

    cache->count++;
    return 1;
}

// Free all allocated memory used by the cache.
void freeCache(Cache *cache) {

    if (cache == NULL)
        return;

    // Free doubly linked list nodes
    Node *temp = cache->head;

    while (temp != NULL) {
        Node *next = temp->next;
        free(temp);
        temp = next;
    }

    // Free HashMap entries
    for (int i = 0; i < cache->mapSize; i++) {
        HashMap *entry = cache->map[i];

        while (entry != NULL) {
            HashMap *next = entry->next;
            free(entry);
            entry = next;
        }
    }
    free(cache->map);
    free(cache);
}

// Main function: reads commands and performs cache operations.
int main() {

    Cache *cache = NULL;

    char command[20];
    char data[DATA_SIZE];

    int capacity;
    int key;

    while (scanf("%19s", command) == 1) {

        if (strcmp(command, "createCache") == 0) {

            if (scanf("%d", &capacity) != 1)
                break;

            Cache *newCache = createCache(capacity);

            if (newCache != NULL) {
                freeCache(cache);
                cache = newCache;
            }
        }
        else if (strcmp(command, "put") == 0) {

            if (scanf("%d %99s", &key, data) != 2)
                break;

            if (cache != NULL)
                put(cache, key, data);
        }
        else if (strcmp(command, "get") == 0) {

            if (scanf("%d", &key) != 1)
                break;

            if (cache != NULL) {

                char *result = get(cache, key);

                if (result != NULL)
                    printf("%s\n", result);
                else
                    printf("NULL\n");
            }
            else {
                printf("NULL\n");
            }
        }
        else if (strcmp(command, "exit") == 0) {
            break;
        }
    }
    freeCache(cache);
    return 0;
}