
#define _CRT_SECURE_NO_WARNINGS

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

// Константы программы
#define MAX_NODE_LENGTH 50
#define MAX_EVENTS 10000
#define MIN_ARCHIVE_RECORDS 20
#define ARCHIVE_INTERVAL 30
#define DUPLICATE_INTERVAL 10
#define MINUTES_IN_DAY 1440
#define ARCHIVE_FILE "archive.txt"

// Структура события
typedef struct {
    int h;
    int m;
    char node[MAX_NODE_LENGTH];
    int messages;
    int size;
} Event;

// Прототипы функций
int getTime(Event event);
int readInputLine(char* buffer, int size);
int readEvent(Event* event);
int isDuplicate(Event* events, int count, Event event);
int shouldArchive(Event* events, int count);
int filterDuplicates(Event* events, int count, Event* unique);
int writeArchive(Event* events, int count);
int processBuffer(Event* buffer, int count, int force);

// Перевод времени в минуты
int getTime(Event event) {
    return event.h * 60 + event.m;
}

// Чтение строки
int readInputLine(char* buffer, int size) {
    if (fgets(buffer, size, stdin) == NULL) {
        return 0;
    }

    // Удаление символа новой строки
    buffer[strcspn(buffer, "\n")] = '\0';

    return 1;
}

// Чтение и проверка события
// 1  - успешно
// 0  - конец ввода
// -1 - ошибка данных
int readEvent(Event* event) {
    char input[256];

    if (!readInputLine(input, sizeof(input))) {
        return 0;
    }

    int result = sscanf(
        input,
        "%d:%d %49s %d %d",
        &event->h,
        &event->m,
        event->node,
        &event->messages,
        &event->size
    );

    if (result != 5) {
        return -1;
    }

    // Проверка времени
    if (event->h < 0 || event->h > 23 ||
        event->m < 0 || event->m > 59) {
        return -1;
    }

    // Проверка числовых значений
    if (event->messages < 0 || event->size < 0) {
        return -1;
    }

    return 1;
}

// Поиск дубликатов
int isDuplicate(Event* events, int count, Event event) {
    int currentTime = getTime(event);

    for (int i = 0; i < count; i++) {

        if (strcmp(events[i].node, event.node) == 0 &&
            events[i].messages == event.messages) {

            int previousTime = getTime(events[i]);

            int difference = abs(currentTime - previousTime);

            // Учет перехода через полночь
            if (difference > MINUTES_IN_DAY / 2) {
                difference = MINUTES_IN_DAY - difference;
            }

            if (difference <= DUPLICATE_INTERVAL) {
                return 1;
            }
        }
    }

    return 0;
}

// Проверка условий архивирования
int shouldArchive(Event* events, int count) {

    if (events == NULL || count < MIN_ARCHIVE_RECORDS) {
        return 0;
    }

    int firstTime = getTime(events[0]);
    int lastTime = getTime(events[count - 1]);

    int interval = lastTime - firstTime;

    // Учет перехода через полночь
    if (interval < 0) {
        interval += MINUTES_IN_DAY;
    }

    return interval >= ARCHIVE_INTERVAL;
}

// Фильтрация повторяющихся событий
int filterDuplicates(Event* events, int count, Event* unique) {

    if (events == NULL || unique == NULL || count <= 0) {
        return 0;
    }

    int uniqueCount = 0;

    for (int i = 0; i < count; i++) {

        if (!isDuplicate(unique, uniqueCount, events[i])) {
            unique[uniqueCount] = events[i];
            uniqueCount++;
        }
    }

    return uniqueCount;
}

// Запись событий в архивный файл
int writeArchive(Event* events, int count) {

    if (events == NULL || count <= 0) {
        return 0;
    }

    FILE* file = fopen(ARCHIVE_FILE, "a");

    if (file == NULL) {
        printf("Ошибка открытия файла архива.\n");
        return 0;
    }

    int success = 1;

    for (int i = 0; i < count; i++) {

        if (fprintf(
            file,
            "%02d:%02d %s %d %d\n",
            events[i].h,
            events[i].m,
            events[i].node,
            events[i].messages,
            events[i].size
        ) < 0) {
            success = 0;
            break;
        }
    }

    if (fclose(file) != 0) {
        success = 0;
    }

    if (!success) {
        printf("Ошибка записи в архив.\n");
        return 0;
    }

    printf("В архив записано событий: %d\n", count);

    return 1;
}

// Обработка накопленных событий
// force = 1 означает принудительную запись оставшихся событий
// Возвращает количество записанных событий или -1 при ошибке
int processBuffer(Event* buffer, int count, int force) {

    if (buffer == NULL || count <= 0) {
        return 0;
    }

    // Проверка условий архивирования
    if (!force && !shouldArchive(buffer, count)) {
        return 0;
    }

    // Выделение памяти для уникальных событий
    Event* unique = (Event*)malloc(count * sizeof(Event));

    if (unique == NULL) {
        printf("Ошибка выделения памяти для фильтрации.\n");
        return -1;
    }

    // Удаление повторяющихся записей
    int uniqueCount = filterDuplicates(
        buffer,
        count,
        unique
    );

    // Запись уникальных событий
    int result = 0;

    if (uniqueCount > 0) {
        if (writeArchive(unique, uniqueCount)) {
            result = uniqueCount;
        }
        else {
            result = -1;
        }
    }

    free(unique);

    return result;
}

int main(void) {
    setlocale(LC_ALL, "RUS");

    // Выделение памяти для событий
    Event* events = (Event*)malloc(
        MAX_EVENTS * sizeof(Event)
    );

    if (events == NULL) {
        printf("Ошибка выделения памяти.\n");
        return 1;
    }

    int count = 0;
    int received = 0;
    int duplicates = 0;
    int invalid = 0;
    int archived = 0;
    int archivedCount = 0;

    printf("Программа обработки событий сервера\n");
    printf("Введите события в формате:\n");
    printf("ЧЧ:ММ узел сообщения размер\n");
    printf("Для завершения нажмите Ctrl+Z, затем Enter.\n\n");

    // Основной цикл обработки событий
    while (count < MAX_EVENTS) {

        Event event;

        int result = readEvent(&event);

        // Завершение ввода
        if (result == 0) {
            break;
        }

        // Обработка некорректной строки
        if (result == -1) {
            invalid++;
            printf("Ошибка ввода. Событие пропущено.\n");
            continue;
        }

        received++;

        // Проверка на дубликат среди всех ранее принятых событий
        if (isDuplicate(events, count, event)) {
            duplicates++;

            printf(
                "Обнаружен дубликат: %02d:%02d %s\n",
                event.h,
                event.m,
                event.node
            );

            continue;
        }

        // Сохранение уникального события
        events[count] = event;
        count++;

        // Количество событий, ожидающих архивирования
        int pendingCount = count - archivedCount;

        // Проверка условий автоматического архивирования
        if (shouldArchive(
            events + archivedCount,
            pendingCount
        )) {

            int written = processBuffer(
                events + archivedCount,
                pendingCount,
                0
            );

            if (written >= 0) {
                archived += written;
                archivedCount = count;
            }
        }
    }

    // Запись оставшихся событий при завершении ввода
    int remaining = count - archivedCount;

    if (remaining > 0) {

        printf("\nЗапись оставшихся событий в архив...\n");

        int written = processBuffer(
            events + archivedCount,
            remaining,
            1
        );

        if (written >= 0) {
            archived += written;
            archivedCount = count;
        }
        else {
            printf("Не удалось записать оставшиеся события.\n");
        }
    }

    // Итоговая статистика
    printf("\n========== ИТОГИ РАБОТЫ ==========\n");
    printf("Получено корректных событий: %d\n", received);
    printf("Уникальных событий: %d\n", count);
    printf("Обнаружено дубликатов: %d\n", duplicates);
    printf("Некорректных строк: %d\n", invalid);
    printf("Записано в архив: %d\n", archived);
    printf("Осталось неархивированных событий: %d\n",
        count - archivedCount);

    // Освобождение памяти
    free(events);

    printf("\nПамять освобождена.\n");
    printf("Работа программы завершена.\n");

    return 0;
}
