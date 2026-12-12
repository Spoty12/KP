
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
int writeArchive(Event* events, int count);
void processBuffer(Event* buffer, int count, int force);

// Главная функция программы
int main(void) {
    setlocale(LC_ALL, "Russian");

    // Выделение памяти для событий
    Event* events = (Event*)malloc(MAX_EVENTS * sizeof(Event));
    Event* buffer = (Event*)malloc(MAX_EVENTS * sizeof(Event));

    if (events == NULL || buffer == NULL) {
        printf("Ошибка выделения памяти!\n");

        free(events);
        free(buffer);

        return 1;
    }

    int received = 0;
    int duplicates = 0;
    int archived = 0;
    int bufferCount = 0;

    printf("Программа обработки событий сервера.\n");
    printf("Формат записи: час:минута узел сообщения размер\n");
    printf("Пример: 12:30 server1 150 2048\n");
    printf("Для завершения ввода нажмите Ctrl+Z, затем Enter.\n\n");

    Event event;

    while (received < MAX_EVENTS) {
        int result = readEvent(&event);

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

        // Проверка дубликатов среди ранее полученных событий
        if (isDuplicate(events, received - 1, event)) {
            duplicates++;
            continue;
        }

        // Сохранение уникального события
        events[received - 1] = event;

        buffer[bufferCount] = event;
        bufferCount++;

        // Проверка условий архивирования
        if (shouldArchive(buffer, bufferCount)) {
            if (writeArchive(buffer, bufferCount)) {
                archived += bufferCount;
                bufferCount = 0;
            }
        }
    }

    // Обработка оставшихся событий после завершения ввода
    if (bufferCount > 0) {
        if (writeArchive(buffer, bufferCount)) {
            archived += bufferCount;
        }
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

// Фильтрация повторяющихся записей в буфере
int filterDuplicates(Event* buffer, int count, Event* unique) {
    int uniqueCount = 0;

    for (int i = 0; i < count; i++) {
        if (!isDuplicate(unique, uniqueCount, buffer[i])) {
            unique[uniqueCount] = buffer[i];
            uniqueCount++;
        }
    }

    return uniqueCount;
}

// Запись событий в архивный файл
int writeArchive(Event* events, int count) {
    FILE* file = fopen(ARCHIVE_FILE, "a");

    if (file == NULL) {
        printf("Ошибка открытия файла архива!\n");
        return 0;
    }

    for (int i = 0; i < count; i++) {
        fprintf(file, "%02d:%02d %s %d %d\n",
            events[i].h,
            events[i].m,
            events[i].node,
            events[i].messages,
            events[i].size);
    }

    fclose(file);

    return 1;
}

// Обработка буфера событий
void processBuffer(Event* buffer, int count, int force) {
    if (count == 0) {
        return;
    }

    if (!force && !shouldArchive(buffer, count)) {
        return;
    }

    Event* unique = (Event*)malloc(count * sizeof(Event));

    if (unique == NULL) {
        printf("Ошибка выделения памяти для фильтрации!\n");
        return;
    }

    // Удаление дубликатов из буфера
    int uniqueCount = filterDuplicates(buffer, count, unique);

    // Запись уникальных событий в архив
    if (uniqueCount > 0) {
        if (writeArchive(unique, uniqueCount)) {
            printf("В архив записано событий: %d\n", uniqueCount);
        }
    }

    free(unique);
}
