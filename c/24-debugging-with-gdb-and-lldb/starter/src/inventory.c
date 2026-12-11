/* Bug 1 (crash): looks up items in a linked list.
 *   ./inventory banana cherry    works
 *   ./inventory banana kiwi      Segmentation fault       */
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
    struct item *it = head;
    while (strcmp(it->name, name) != 0) {
        it = it->next;
    }
    return it;
}

int main(int argc, char *argv[]) {
    struct item *head = NULL;
    head = add(head, "apple", 3);
    head = add(head, "banana", 12);
    head = add(head, "cherry", 7);

    for (int i = 1; i < argc; i++) {
        struct item *it = find(head, argv[i]);
        printf("%s: %d\n", it->name, it->qty);
    }

    while (head != NULL) {
        struct item *next = head->next;
        free(head);
        head = next;
    }
    return 0;
}
