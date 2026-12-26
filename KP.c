#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <limits.h>
#include <errno.h>

#define MAX_NODE_LENGTH 50
#define MAX_EVENTS 10000
#define MIN_ARCHIVE_RECORDS 20
#define ARCHIVE_INTERVAL 30
#define DUPLICATE_INTERVAL 10
#define MINUTES_IN_DAY 1440

#define INPUT_FILE "input.txt"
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
int readEvent(FILE* source, Event* event);
int readInputLine(FILE* source, char* input);
int parseNumber(char* text, int* value);
int getTime(Event event);
int isDuplicate(Event* events, int count, Event event);
int shouldArchive(Event* events, int count);
int writeArchive(Event* events, int count);

// Главная функция программы
int main(void) {
    setlocale(LC_ALL, "Russian");

    FILE* source = stdin;
    char mode[256];
    printf("1. Ввод с клавиатуры\n2. Чтение из input.txt\n");
    printf("Выберите режим (1 или 2):\n");
    if (readInputLine(stdin, mode) != 1 ||
        (strcmp(mode, "1") != 0 && strcmp(mode, "2") != 0)) {
        printf("Неверный режим ввода.\n");
        return 1;
    }

    if (mode[0] == '2') {
        source = fopen(INPUT_FILE, "r");
        if (source == NULL) {
            printf("Ошибка открытия input.txt!\n");
            return 1;
        }
    }

    // Выделение памяти для событий
    Event* events = (Event*)malloc(MAX_EVENTS * sizeof(Event));
    Event* buffer = (Event*)malloc(MAX_EVENTS * sizeof(Event));

    if (events == NULL || buffer == NULL) {
        printf("Ошибка выделения памяти!\n");

        if (source != stdin) fclose(source);
        free(events);
        free(buffer);

        return 1;
    }

    int received = 0;
    int uniqueCount = 0;
    int duplicates = 0;
    int archived = 0;
    int bufferCount = 0;

    printf("Программа обработки событий сервера.\n");
    printf("Формат записи: час:минута узел сообщения размер\n");
    printf("Пример: 12:30 server1 150 2048\n");
    if (source == stdin)
        printf("Для завершения ввода нажмите Ctrl+Z, затем Enter.\n\n");

    Event event;

    while (received < MAX_EVENTS) {
        int result = readEvent(source, &event);

        if (result == -2) {
            printf("Ошибка чтения данных!\n");
            if (source != stdin) fclose(source);
            free(events);
            free(buffer);
            return 1;
        }

        // Завершение ввода
        if (result == 0) {
            break;
        }

        // Некорректная запись
        if (result == -1) {
            printf("Ошибка формата записи. Пропуск события.\n");
            continue;
        }

        received++;

        // Сравниваем только с сохранёнными уникальными событиями
        if (isDuplicate(events, uniqueCount, event)) {
            duplicates++;
            continue;
        }

        // Сохранение уникального события
        events[uniqueCount] = event;
        uniqueCount++;

        buffer[bufferCount] = event;
        bufferCount++;

        // Проверка условий архивирования
        if (shouldArchive(buffer, bufferCount)) {
            if (!writeArchive(buffer, bufferCount)) {
                if (source != stdin) fclose(source);
                free(events);
                free(buffer);
                return 1;
            }

            archived += bufferCount;
            bufferCount = 0;
        }
    }

    if (source != stdin && fclose(source) != 0) {
        printf("Ошибка закрытия input.txt!\n");
        free(events);
        free(buffer);
        return 1;
    }

    // Обработка оставшихся событий после завершения ввода
    if (bufferCount > 0) {
        if (!writeArchive(buffer, bufferCount)) {
            free(events);
            free(buffer);
            return 1;
        }

        archived += bufferCount;
    }

    // Вывод итоговой статистики
    printf("\nИтоговая статистика:\n");
    printf("Получено событий: %d\n", received);
    printf("Обнаружено дубликатов: %d\n", duplicates);
    printf("Записано в архив: %d\n", archived);

    // Освобождение памяти
    free(events);
    free(buffer);

    printf("\nПрограмма завершена.\n");

    return 0;
}

// Перевод времени в минуты
int getTime(Event event) {
    return event.h * 60 + event.m;
}

// Читаем одну строку. Слишком длинную строку пропускаем целиком.
int readInputLine(FILE* source, char* input) {
    if (source == stdin) {
        if (fgets(input, 256, source) == NULL)
            return ferror(source) ? -2 : 0;

        char* newline = strchr(input, '\n');
        if (newline != NULL) {
            *newline = '\0';
            return 1;
        }
    }
    else {
        int result = fscanf(source, "%255[^\n]", input);
        if (result == EOF)
            return ferror(source) ? -2 : 0;
        if (result == 0) input[0] = '\0';
    }

    int c = fgetc(source);
    if (c == EOF) return ferror(source) ? -2 : 1;
    if (c == '\n') return 1;

    while (c != '\n' && c != EOF)
        c = fgetc(source);
    return ferror(source) ? -2 : -1;
}

// Проверка диапазона перед преобразованием в int
int parseNumber(char* text, int* value) {
    char* end;
    errno = 0;
    long number = strtol(text, &end, 10);
    if (end == text || *end != '\0' || errno == ERANGE ||
        number < 0 || number > INT_MAX) {
        return 0;
    }
    *value = (int)number;
    return 1;
}

// 1 — успех, 0 — конец ввода, -1 — неверная запись, -2 — ошибка чтения
int readEvent(FILE* source, Event* event) {
    char input[256];
    char time[256], node[256], messages[256], size[256], extra;
    int result = readInputLine(source, input);
    if (result != 1) return result;

    // Пятое поле после размера означает лишние данные.
    if (sscanf(input, "%255s %255s %255s %255s %c",
        time, node, messages, size, &extra) != 4 ||
        strlen(node) >= MAX_NODE_LENGTH) {
        return -1;
    }

    strcpy(event->node, node);
    char* colon = strchr(time, ':');
    if (colon == NULL) return -1;
    *colon = '\0';

    if (!parseNumber(time, &event->h) || event->h > 23 ||
        !parseNumber(colon + 1, &event->m) || event->m > 59 ||
        !parseNumber(messages, &event->messages) ||
        !parseNumber(size, &event->size)) {
        return -1;
    }
    return 1;
}

// Поиск дубликатов событий
int isDuplicate(Event* events, int count, Event event) {
    int currentTime = getTime(event);

    for (int i = 0; i < count; i++) {
        // Проверка имени узла и количества сообщений
        if (strcmp(events[i].node, event.node) == 0 &&
            events[i].messages == event.messages) {

            int previousTime = getTime(events[i]);
            int difference = abs(currentTime - previousTime);

            // Учитываем переход через полночь
            if (difference > MINUTES_IN_DAY - difference) {
                difference = MINUTES_IN_DAY - difference;
            }

            // Дубликат, если разница не превышает 10 минут
            if (difference <= DUPLICATE_INTERVAL) {
                return 1;
            }
        }
    }

    return 0;
}

// Проверка условий архивирования
int shouldArchive(Event* events, int count) {
    if (count < MIN_ARCHIVE_RECORDS) {
        return 0;
    }

    int firstTime = getTime(events[0]);
    int lastTime = getTime(events[count - 1]);

    int interval = lastTime - firstTime;

    // Учитываем переход через полночь
    if (interval < 0) {
        interval += MINUTES_IN_DAY;
    }

    return interval >= ARCHIVE_INTERVAL;
}

// Запись событий в архивный файл
int writeArchive(Event* events, int count) {
    FILE* file = fopen(ARCHIVE_FILE, "a");

    if (file == NULL) {
        printf("Ошибка открытия файла архива!\n");
        return 0;
    }

    for (int i = 0; i < count; i++) {
        if (fprintf(file, "%02d:%02d %s %d %d\n",
            events[i].h,
            events[i].m,
            events[i].node,
            events[i].messages,
            events[i].size) < 0) {

            printf("Ошибка записи в архив!\n");
            fclose(file);
            return 0;
        }
    }

    if (fclose(file) != 0) {
        printf("Ошибка закрытия файла архива!\n");
        return 0;
    }

    return 1;
}
