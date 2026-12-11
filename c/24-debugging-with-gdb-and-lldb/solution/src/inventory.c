/* Fixed bug 1: find() walked off the end of the list when the name was
 * missing and passed NULL->name to strcmp. It now returns NULL. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct item {
    char name[32];
    int qty;
    struct item *next;
};

static struct item *add(struct item *head, const char *name, int qty) {
    struct item *it = malloc(sizeof *it);
    if (it == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    snprintf(it->name, sizeof it->name, "%s", name);
    it->qty = qty;
    it->next = head;
    return it;
}

static struct item *find(struct item *head, const char *name) {
    for (struct item *it = head; it != NULL; it = it->next) {
        if (strcmp(it->name, name) == 0) {
            return it;
        }
    }
    return NULL;
}

int main(int argc, char *argv[]) {
    struct item *head = NULL;
    head = add(head, "apple", 3);
    head = add(head, "banana", 12);
    head = add(head, "cherry", 7);

    int status = 0;
    for (int i = 1; i < argc; i++) {
        struct item *it = find(head, argv[i]);
        if (it == NULL) {
            fprintf(stderr, "inventory: %s: no such item\n", argv[i]);
            status = 1;
            continue;
        }
        printf("%s: %d\n", it->name, it->qty);
    }

    while (head != NULL) {
        struct item *next = head->next;
        free(head);
        head = next;
    }
    return status;
}
