/* Библиотека реализует стек и систему управления стеками за счёт односвязных списков */

#include "cstack.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>


/* Структуры */

// Узел стека
struct node
{
    node_t prev;        // Ссылка на предыдущий элемент стека
    unsigned int size;  // Размер хранимых данных
    char data[];        // Адрес, по которому выделяем память и выгружаем данные(используем char, т.к. размер этого типа - 1 байт)
};

// Вершина стека
struct stack_entry
{
    hstack_t handler;   // Уникальный идентификатор стека
    unsigned int size;  // Число элементов в стеке
    node_t node;        // Указатель на узел вершины
    stack_entry_t next; // Указатель на следующую вершину в односвязном списке
};

// Односвязный список из вершин
struct stack_entries
{
    unsigned int size;  // Число стеков
    stack_entry_t head; // Указатель на первую вершину
    stack_entry_t tail; // Указатель на последнюю вершину
};

static struct stack_entries entries = {0u, NULL, NULL};

// Вспомогательный стек освобождённых хэндлеров
struct handler_stack
{
    unsigned int size;
    node_t head;
};

static struct handler_stack freed_handlers = {0u, NULL};

/* Функции */

// Помещает хэндлер в вспомогательный стек
static void handler_push(const hstack_t hstack)
{
    node_t new_node = (node_t)malloc(sizeof(struct node) + sizeof(hstack_t));
    if (new_node == NULL) {
        return;
    }
    new_node->size = sizeof(hstack_t);
    new_node->prev = freed_handlers.head;
    memcpy(new_node->data, &hstack, sizeof(hstack_t));
    freed_handlers.head = new_node;
    freed_handlers.size++;
}

// Извлекает хэндлер из вспомогательного стека, возвращает 1 при успехе
static int handler_pop(hstack_t* hstack)
{
    if (freed_handlers.head == NULL || hstack == NULL) {
        return 0;
    }
    node_t current_node = freed_handlers.head;
    freed_handlers.head = current_node->prev;
    memcpy(hstack, current_node->data, sizeof(hstack_t));
    free(current_node);
    freed_handlers.size--;
    return 1;
}

// Создаёт новый стек
hstack_t stack_new(void)
{
    // Каждый создаваемый стек получает уникальный идентификатор
    static hstack_t handler = 0;

    hstack_t new_handler;
    int reused_handler = handler_pop(&new_handler);

    if (!reused_handler) {
        // Проверка на переполнение 
        if (handler == INT_MAX){
            return -1;
        } 
        new_handler = handler;
        handler++;
    }

    // Создаём новую вершину, выделяя память в куче
    stack_entry_t stack = (stack_entry_t)malloc(sizeof(struct stack_entry));
    
    //Проверка на ошибку выделения памяти
    if (stack == NULL) {
        if (!reused_handler) {
            handler--;
        } else {
            handler_push(new_handler);
        }
        return -1;
    }

    stack->handler = new_handler;
    stack->size = 0u;
    stack->node = NULL;
    stack->next = NULL;

    // Помещаем вершину в список стеков
    if (entries.head == NULL){
        entries.head = stack;
        entries.tail = stack;
    } else {
        entries.tail->next = stack;
        entries.tail = stack;
    }
    entries.size++;
    
    return stack->handler;
}

// Чистит узлы в стеке
void nodes_free(node_t current_node){
    while (current_node != NULL){
        node_t prev_node = current_node->prev; // Сохраняем указатель на предыдущий узел перед освобождением текущего
        free(current_node);
        current_node = prev_node;
    }
}

// Удаляет стек
void stack_free(const hstack_t hstack)
{
    if (entries.head == NULL) {
        return; 
    }

    if (hstack == entries.head->handler){
        hstack_t freed_handler = entries.head->handler;
        // Чистим все узлы стека
        node_t current_node = entries.head->node;
        nodes_free(current_node);

        // Заменяем голову и чистим прежнюю
        stack_entry_t entry = entries.head;
        entries.head = entries.head->next;
        // Если удаляли единственный элемент, обновляем tail
        if (entries.head == NULL) {
            entries.tail = NULL;
        }
        free(entry);
        entries.size--;
        handler_push(freed_handler);
    } else {
        // Ищем стек
        stack_entry_t current_entry = entries.head->next; // Начинаем поиск со второго элемента
        stack_entry_t previous_entry = entries.head;      // Предыдущий элемент - голова

        while(current_entry != NULL){
            if (hstack == current_entry->handler){
                hstack_t freed_handler = current_entry->handler;
                // Чистим все узлы стека
                node_t current_node = current_entry->node;
                nodes_free(current_node);
                
                // Передаём указатель на следующий элемент текущего узла в предыдущий
                previous_entry->next = current_entry->next;
                // Если удаляем последний элемент, обновляем tail
                if (current_entry == entries.tail) {
                    entries.tail = previous_entry;
                }
                free(current_entry);
                entries.size--;
                handler_push(freed_handler);
                return;         
            }
            previous_entry = current_entry;
            current_entry = current_entry->next;
        }
    }
}

// Проверяет хэндлер на валидность(стек соответствующий данному хэндлеру существует)
int stack_valid_handler(const hstack_t hstack)
{
    stack_entry_t entry = entries.head;
    while(entry != NULL){
        if (hstack == entry->handler){
            return 0;
        }
        entry = entry->next;
    }

    return 1;
}

// Получает количество элементов в стеке
unsigned int stack_size(const hstack_t hstack)
{
    stack_entry_t entry = entries.head;
    while(entry != NULL){
        if (hstack == entry->handler){
            return entry->size;
        }
        entry = entry->next;
    }
    
    return 0;
}

// Добавляет элемент данных из буфера в стек
void stack_push(const hstack_t hstack, const void* data_in, const unsigned int size)
{
    if (data_in == NULL || size <= 0) { return; }

    stack_entry_t entry = entries.head;
    while(entry != NULL){
        if (hstack == entry->handler){
            node_t current_node = entry->node;
            // Создаём новый узел
            node_t new_node = (node_t)malloc(sizeof(struct node) + size);
            if (new_node == NULL) {
                return;
            }

            // Сохраняем текущий узел в качестве предыдущего новому
            new_node->size = size;
            new_node->prev = current_node;
            memcpy(new_node->data, data_in, size); // Копируем данные из data_in

            // Обновляем узел на вершине
            entry->node = new_node;
            entry->size++;

            return;
        }
        entry = entry->next;
    }
}

// Извлекает элемент из стека и записывает данные этого элемента в буфер
unsigned int stack_pop(const hstack_t hstack, void* data_out, const unsigned int size)
{
    if (data_out == NULL || size <= 0) { return 0; }

    stack_entry_t entry = entries.head;
    while(entry != NULL){
        if (hstack == entry->handler){
            if (entry->node == NULL) { return 0; }
            // Устанавливаем предыдущий узел текущего в качестве вершины
            node_t current_node = entry->node;
            if (size < current_node->size){ return 0; }
            entry->node = current_node->prev;

            // Копируем данные из текущего узла в буфер
            memcpy(data_out, current_node->data, current_node->size); // Копируем данные в data_out
            unsigned int bytes_to_copy = current_node->size;
            free(current_node); // Чистим текущий узел
            entry->size--;

            return bytes_to_copy;
        }
        entry = entry->next;
    }

    return 0;
}