#include<stdio.h>
#include<stdlib.h>
#include<string.h>

typedef struct Q{
    int key;
    char *data;
    struct Q*next;
    struct Q*prev;
}queue;

typedef struct H{
    queue *add; //contain address of the key

    //using seperate chaining to handle collision
    struct H *next;
    int key;
}hashmap;

//for maintaining information about cache
typedef struct L{
    int capacity;
    int size;
    queue *head;
    queue *tail;
    hashmap **arr;  //arr is a array of pointers which points to hashmap object (or say pointer to a hashmap) which then those object (*add in hashmap) points the nodes present in queue
}LRUCache;

int createCache(LRUCache *c, int cap){
    if(c == NULL || cap <=0)return 0;

    c->capacity = cap;
    c->size = 0;
    c->head = NULL;
    c->tail = NULL;
    
    c->arr = malloc(cap * sizeof(*(c->arr)));
    if(c->arr == NULL)return 0;
    
    for(int i =0;i<cap;i++){
        *(c->arr + i)  = NULL;
    }
    return 1;
}

queue *createNode(int key, const char *data){
    if(data == NULL)return NULL;
    queue *temp = malloc(sizeof(*temp));
    if(temp == NULL)return NULL;

    temp->data = malloc(strlen(data) + 1);
    if(temp ->data == NULL){
        free(temp);
        return NULL;
    }

    temp->key = key;
    strcpy(temp->data, data);
    temp->next = NULL;
    temp->prev = NULL;

    return temp;
}

//to calcuate hash index
int hashFunction(int key, int capacity){
    return ((key % capacity) + capacity) % capacity;
}

queue * search(LRUCache *c, int key){
    if (c == NULL || c->arr == NULL) return NULL;
    //find hash index
    int idx = hashFunction(key, c->capacity);

    //check if the idx exist in hashmap
    hashmap *curr = *(c->arr + idx);
    while(curr){
        if(curr->key == key)return curr->add;
        curr= curr->next;
    }

    return NULL;
}

//only manage doubly linkedList
void insertAtHead(LRUCache *c, queue *newNode){
    if(c == NULL || newNode == NULL)return;
    if(c->head == NULL){
        c->head = newNode;
        c->tail = newNode;
    }else{
        newNode->prev = NULL;
        newNode->next = c->head;
        c->head->prev = newNode;
        c->head = newNode;
    }
}

//for inserting pointer of queue to the hash
int insertHash(LRUCache *c, queue *newNode){
    if(c == NULL || c->arr == NULL || newNode == NULL)return 0;

    int idx = hashFunction(newNode->key, c->capacity);
    if(idx < 0 || idx >= c->capacity)return 0;

    hashmap *new = malloc(sizeof(*new));
    if(new == NULL)return 0;

    new->key = newNode -> key;
    new->add = newNode;

    new->next = *(c->arr + idx);
    *(c->arr + idx) = new;

    return 1;
}

//making new MRU
void moveToHead(LRUCache * c, queue *node){
    if(c == NULL || node == NULL)return;

    //check if head
    if(c->head == node){
        //do nothing
        return;
    }else if(c->tail == node){
        c->tail = c->tail->prev;
        c->tail->next = NULL;

        node->next = c->head;
        c->head->prev = node;
        node->prev = NULL;
        c->head = node;
    }else{
        //if in middle
        node->prev->next = node->next;
        node->next->prev = node->prev;
        node->next = c->head;
        c->head->prev = node;
        node->prev = NULL;

        c->head = node;
    }
}

//remove LRU
queue *removeTail(LRUCache *c){
    if(c == NULL || c->head == NULL)return NULL;

    queue *temp = c->tail;

    if(c->head->next == NULL){
        //only one node
        c->head = NULL;
        c->tail = NULL;
        return temp;
    }else{
        //more than 1 node
        c->tail = c->tail->prev;
        c->tail->next = NULL;
        temp->prev = NULL;
        temp->next = NULL;

        return temp;
    }
}

//removing node from hashmap
int deleteHash(LRUCache *c, int key){
    if(c == NULL || c->arr == NULL)return 0;

    int idx = hashFunction(key, c->capacity);

    hashmap *curr = *(c->arr + idx);
    hashmap *prev = NULL;

    while(curr){
        if(curr->key == key){
            if(prev == NULL){
                //first node in hash
                *(c->arr + idx) = curr->next;
            }else{
                prev->next = curr->next;
            }
            free(curr);
            return 1;
        }
        prev = curr;
        curr = curr->next;
    }

    return 0;
}

queue *get (LRUCache *c , int key){
    queue *temp = search(c, key);
    if(temp == NULL)return NULL;

    moveToHead(c, temp);

    return temp;
}

int put(LRUCache *c, int key, const char *data) {
    if (c == NULL || c->arr == NULL || data == NULL) return 0;

    // Check if key already exists
    queue *exist = search(c, key);

    if (exist != NULL) {
        char *newData = malloc(strlen(data) + 1);
        if (newData == NULL) return 0;

        strcpy(newData, data);

        free(exist->data);
        exist->data = newData;

        moveToHead(c, exist);
        return 1;
    }

    // Create a new node
    queue *temp = createNode(key, data);
    if (temp == NULL) return 0;

    // Insert into HashMap first
    if (!insertHash(c, temp)) {
        free(temp->data);
        free(temp);
        return 0;
    }

    // Insert into the linked list
    insertAtHead(c, temp);
    c->size++;

    // Evict LRU if capacity is exceeded
    if (c->size > c->capacity) {
        queue *q = removeTail(c);

        if (q == NULL) return 0;

        deleteHash(c, q->key);

        free(q->data);
        free(q);

        c->size--;
    }

    return 1;
}

void freeCache(LRUCache *c) {
    if (c == NULL) return;

    // Free doubly linked list
    queue *curr = c->head;

    while (curr != NULL) {
        queue *temp = curr;
        curr = curr->next;

        free(temp->data);
        free(temp);
    }

    // Free HashMap entries
    if (c->arr != NULL) {
        for (int i = 0; i < c->capacity; i++) {
            hashmap *currHash = *(c->arr + i);

            while (currHash != NULL) {
                hashmap *temp = currHash;
                currHash = currHash->next;

                free(temp);
            }
        }

        free(c->arr);
    }

    // Reset cache
    c->head = NULL;
    c->tail = NULL;
    c->arr = NULL;
    c->size = 0;
    c->capacity = 0;
}

int main() {
    LRUCache cache;
    int capacity;

    if (scanf("%d", &capacity) != 1)
        return 1;

    if (!createCache(&cache, capacity)) {
        printf("Cache initialization failed\n");
        return 1;
    }

    char command[20];
    int key;
    char data[1000];

    while (scanf("%19s", command) == 1) {

        if (strcmp(command, "exit") == 0) {
            break;
        }

        if (strcmp(command, "put") == 0) {
            if (scanf("%d %999s", &key, data) != 2)
                break;

            put(&cache, key, data);
        }
        else if (strcmp(command, "get") == 0) {
            if (scanf("%d", &key) != 1)
                break;

            queue *result = get(&cache, key);

            if (result != NULL)
                printf("%s\n", result->data);
            else
                printf("NULL\n");
        }
    }

    freeCache(&cache);

    return 0;
}
