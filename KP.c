
#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

#define MAX_NODE_LENGTH 50
#define MAX_EVENTS 10000
#define MIN_ARCHIVE_RECORDS 20
#define ARCHIVE_INTERVAL 30
#define DUPLICATE_INTERVAL 10
#define MINUTES_IN_DAY 1440

#define ARCHIVE_FILE "archive.txt"

// Структура для хранения информации о событии
typedef struct {
    int h;
    int m;
    char node[MAX_NODE_LENGTH];
    int messages;
    int size;
} Event;

// Объявления функций
int readEvent(Event* event);
int readInputLine(char* input, int size);
int getTime(Event event);
int isDuplicate(Event* events, int count, Event event);
int shouldArchive(Event* events, int count);
int filterDuplicates(Event* buffer, int count, Event* unique);
void writeArchive(Event* events, int count);
void processBuffer(Event* buffer, int count);

// Перевод времени в минуты
int getTime(Event event) {
    return event.h * 60 + event.m;
}

// Чтение входных данных и проверка корректности
int readEvent(Event* event) {
    char input[256];

    if (event == NULL) {
        return -1;
    }

    if (!readInputLine(input, sizeof(input))) {
        return 0;
    }

    // Разбор введённой строки
    if (sscanf(input, "%d:%d %49s %d %d",
        &event->h,
        &event->m,
        event->node,
        &event->messages,
        &event->size) != 5) {
        return -1;
    }

    // Проверка часов
    if (event->h < 0 || event->h > 23) {
        return -1;
    }

    // Проверка минут
    if (event->m < 0 || event->m > 59) {
        return -1;
    }

    // Проверка имени узла
    if (strlen(event->node) == 0) {
        return -1;
    }

    // Проверка количества сообщений
    if (event->messages < 0) {
        return -1;
    }

    // Проверка размера события
    if (event->size < 0) {
        return -1;
    }

    return 1;
}

// Чтение строки из стандартного ввода
int readInputLine(char* input, int size) {
    if (fgets(input, size, stdin) == NULL) {
        return 0;
    }

    // Удаление символа переноса строки
    char* newline = strchr(input, '\n');

    if (newline != NULL) {
        *newline = '\0';
    }

    return 1;
}

int main(void) {
    setlocale(LC_ALL, "Russian");

    // Выделение памяти для массивов событий
    Event* events = (Event*)malloc(MAX_EVENTS * sizeof(Event));
    Event* buffer = (Event*)malloc(MAX_EVENTS * sizeof(Event));

    // Проверка успешного выделения памяти
    if (events == NULL || buffer == NULL) {
        printf("Ошибка выделения памяти!\n");

        free(events);
        free(buffer);

        return 1;
    }

    printf("Программа обработки событий запущена.\n");

    // Освобождение выделенной памяти
    free(events);
    free(buffer);

    return 0;
}
