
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

// Структура для хранения информации о событии
typedef struct {
    int h;                          // Часы
    int m;                          // Минуты
    char node[MAX_NODE_LENGTH];     // Имя узла
    int messages;                   // Количество сообщений
    int size;                       // Размер данных
} Event;

// Прототипы функций
int getTime(Event event);
int readInputLine(char* buffer, int size);
int readEvent(Event* event);
int isDuplicate(Event* events, int count, Event event);
int shouldArchive(Event* events, int count);
int filterDuplicates(Event* events, int count, Event* unique);
int writeArchive(Event* events, int count);

// Перевод времени в минуты
int getTime(Event event) {
    return event.h * 60 + event.m;
}

// Чтение строки из консоли
int readInputLine(char* buffer, int size) {
    if (fgets(buffer, size, stdin) == NULL) {
        return 0;
    }

    // Удаление символа новой строки
    buffer[strcspn(buffer, "\n")] = '\0';

    return 1;
}

// Чтение и проверка одного события
// 1  - событие прочитано успешно
// 0  - конец ввода
// -1 - ошибка данных
int readEvent(Event* event) {
    char input[256];

    if (!readInputLine(input, sizeof(input))) {
        return 0;
    }

    // Разбор строки
    int result = sscanf(
        input,
        "%d:%d %49s %d %d",
        &event->h,
        &event->m,
        event->node,
        &event->messages,
        &event->size
    );

    // Проверка количества параметров
    if (result != 5) {
        return -1;
    }

    // Проверка часов и минут
    if (event->h < 0 || event->h > 23 ||
        event->m < 0 || event->m > 59) {
        return -1;
    }

    // Проверка количества сообщений и размера
    if (event->messages < 0 || event->size < 0) {
        return -1;
    }

    return 1;
}

// Проверка события на дубликат
int isDuplicate(Event* events, int count, Event event) {
    int currentTime = getTime(event);

    // Перебор ранее сохранённых событий
    for (int i = 0; i < count; i++) {

        // Проверка совпадения узла и количества сообщений
        if (strcmp(events[i].node, event.node) == 0 &&
            events[i].messages == event.messages) {

            int previousTime = getTime(events[i]);

            // Вычисление разницы во времени
            int difference = abs(currentTime - previousTime);

            // Учитываем переход через полночь
            if (difference > MINUTES_IN_DAY / 2) {
                difference = MINUTES_IN_DAY - difference;
            }

            // Проверка временного интервала
            if (difference <= DUPLICATE_INTERVAL) {
                return 1;
            }
        }
    }

    return 0;
}

// Проверка условий архивирования
int shouldArchive(Event* events, int count) {

    // Проверка количества событий
    if (events == NULL || count < MIN_ARCHIVE_RECORDS) {
        return 0;
    }

    // Получение времени первого и последнего события
    int firstTime = getTime(events[0]);
    int lastTime = getTime(events[count - 1]);

    // Вычисление временного интервала
    int interval = lastTime - firstTime;

    // Учитываем переход через полночь
    if (interval < 0) {
        interval += MINUTES_IN_DAY;
    }

    // Проверка минимального временного интервала
    if (interval >= ARCHIVE_INTERVAL) {
        return 1;
    }

    return 0;
}

// Фильтрация повторяющихся событий
int filterDuplicates(Event* events, int count, Event* unique) {

    if (events == NULL || unique == NULL || count <= 0) {
        return 0;
    }

    int uniqueCount = 0;

    // Перебор всех событий
    for (int i = 0; i < count; i++) {

        // Проверка события на дубликат
        if (!isDuplicate(unique, uniqueCount, events[i])) {

            // Сохранение уникального события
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

    // Открытие файла для добавления записей
    FILE* file = fopen(ARCHIVE_FILE, "a");

    if (file == NULL) {
        printf("Ошибка открытия файла архива.\n");
        return 0;
    }

    // Запись каждого события
    for (int i = 0; i < count; i++) {

        fprintf(
            file,
            "%02d:%02d %s %d %d\n",
            events[i].h,
            events[i].m,
            events[i].node,
            events[i].messages,
            events[i].size
        );
    }

    fclose(file);

    printf("В архив записано событий: %d\n", count);

    return 1;
}

int main(void) {
    setlocale(LC_ALL, "RUS");

    // Выделение памяти для массива событий
    Event* events = (Event*)malloc(
        MAX_EVENTS * sizeof(Event)
    );

    if (events == NULL) {
        printf("Ошибка выделения памяти.\n");
        return 1;
    }

    int count = 0;       // Количество уникальных событий
    int received = 0;    // Общее количество полученных событий
    int duplicates = 0;  // Количество дубликатов

    printf("Программа обработки событий сервера\n");
    printf("Введите события в формате:\n");
    printf("ЧЧ:ММ узел сообщения размер\n");
    printf("Для завершения ввода нажмите Ctrl+Z, затем Enter.\n\n");

    // Основной цикл чтения событий
    while (count < MAX_EVENTS) {
        Event event;

        int result = readEvent(&event);

        // Завершение ввода
        if (result == 0) {
            break;
        }

        // Пропуск некорректной строки
        if (result == -1) {
            printf("Ошибка ввода события. Строка пропущена.\n");
            continue;
        }

        received++;

        // Проверка на дубликат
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
    }

    // Вывод итоговой статистики
    printf("\nОбработка завершена.\n");
    printf("Получено событий: %d\n", received);
    printf("Уникальных событий: %d\n", count);
    printf("Обнаружено дубликатов: %d\n", duplicates);

    // Освобождение памяти
    free(events);

    return 0;
}
