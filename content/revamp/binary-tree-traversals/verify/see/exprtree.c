/* Expression trees: build from postfix with a stack, evaluate by post-order,
   print the prefix, infix and postfix forms. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct enode {
    char op;                            /* a digit, or one of + - * / */
    struct enode *left, *right;
};

static struct enode *new_enode(char op)
{
    struct enode *t = malloc(sizeof *t);
    if (t == NULL) {
        printf("out of memory\n");
        exit(EXIT_FAILURE);
    }
    t->op = op;
    t->left = t->right = NULL;
    return t;
}

static void free_tree(struct enode *t)
{
    if (t == NULL)
        return;
    free_tree(t->left);
    free_tree(t->right);
    free(t);
}

/* Build the tree of a postfix string of one-digit operands and + - * /.
   Returns NULL if the string is malformed. stack: room for strlen(s) nodes. */
struct enode *build(const char *s, struct enode **stack)
{
    int top = -1;
    int digit;
    struct enode *t;
    for (; *s != '\0'; s++) {
        if (*s == ' ')
            continue;
        digit = isdigit((unsigned char)*s);
        if (!digit && (strchr("+-*/", *s) == NULL || top < 1))
            break;                      /* bad character, or too few operands */
        t = new_enode(*s);
        if (!digit) {
            t->right = stack[top--];    /* popped first: the right operand */
            t->left = stack[top--];
        }
        stack[++top] = t;
    }
    if (*s == '\0' && top == 0)
        return stack[0];
    while (top >= 0)                    /* malformed: free what was built */
        free_tree(stack[top--]);
    return NULL;
}

/* Evaluate by post-order: both operands first, then the operator.
   Returns 0 on division by zero, 1 otherwise. */
int eval(const struct enode *t, int *out)
{
    int a, b;
    if (isdigit((unsigned char)t->op)) {
        *out = t->op - '0';
        return 1;
    }
    if (!eval(t->left, &a) || !eval(t->right, &b))
        return 0;
    switch (t->op) {
    case '+': *out = a + b; return 1;
    case '-': *out = a - b; return 1;
    case '*': *out = a * b; return 1;
    default:                            /* '/' */
        if (b == 0)
            return 0;
        *out = a / b;
        return 1;
    }
}

static void prefix(const struct enode *t)      /* pre-order */
{
    if (t == NULL)
        return;
    printf(" %c", t->op);
    prefix(t->left);
    prefix(t->right);
}

static void postfix(const struct enode *t)     /* post-order */
{
    if (t == NULL)
        return;
    postfix(t->left);
    postfix(t->right);
    printf(" %c", t->op);
}

static void infix(const struct enode *t)       /* in-order, with brackets */
{
    if (t->left == NULL) {
        printf("%c", t->op);
        return;
    }
    printf("(");
    infix(t->left);
    printf(" %c ", t->op);
    infix(t->right);
    printf(")");
}

static void show(const char *s)
{
    struct enode **stack;
    struct enode *root;
    int v;
    stack = malloc((strlen(s) + 1) * sizeof *stack);
    if (stack == NULL) {
        printf("out of memory\n");
        exit(EXIT_FAILURE);
    }
    root = build(s, stack);
    free(stack);
    printf("%s:", s);
    if (root == NULL) {
        printf(" malformed\n");
        return;
    }
    printf("\n  prefix: ");
    prefix(root);
    printf("\n  infix:   ");
    infix(root);
    printf("\n  postfix:");
    postfix(root);
    if (eval(root, &v))
        printf("\n  value:   %d\n", v);
    else
        printf("\n  value:   division by zero\n");
    free_tree(root);
}

int main(void)
{
    show("34+52-*");
    show("234*+5-");
    show("34+-");
    show("345+");
    show("82/");
    show("84-22-/");
    return 0;
}
