#include <gtk/gtk.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define SCR_WIDTH 256
#define SCR_HEIGHT 192
#define SCR_PIXEL_DATA_SIZE 6144
#define SCR_ATTR_DATA_SIZE 768
#define SCR_FILE_SIZE (SCR_PIXEL_DATA_SIZE + SCR_ATTR_DATA_SIZE)

// Структура для хранения данных SCR
typedef struct {
    uint8_t pixel_data[SCR_PIXEL_DATA_SIZE];
    uint8_t attr_data[SCR_ATTR_DATA_SIZE];
    gboolean loaded;
} SCRData;

// Глобальные переменные
static SCRData scr_data = {0};
static GtkWidget *drawing_area = NULL;
static GtkWindow *main_window = NULL;

// Цвета ZX Spectrum (RGB значения)
static const struct {
    uint8_t r, g, b;
} zx_colors[16] = {
    {0, 0, 0},       // 0: черный
    {0, 0, 0xC0},    // 1: синий
    {0xC0, 0, 0},    // 2: красный
    {0xC0, 0, 0xC0}, // 3: пурпурный
    {0, 0xC0, 0},    // 4: зеленый
    {0, 0xC0, 0xC0}, // 5: голубой
    {0xC0, 0xC0, 0}, // 6: желтый
    {0xC0, 0xC0, 0xC0}, // 7: белый
    {0, 0, 0},       // 8: яркий черный
    {0, 0, 0xFF},    // 9: яркий синий
    {0xFF, 0, 0},    // 10: яркий красный
    {0xFF, 0, 0xFF}, // 11: яркий пурпурный
    {0, 0xFF, 0},    // 12: яркий зеленый
    {0, 0xFF, 0xFF}, // 13: яркий голубой
    {0xFF, 0xFF, 0}, // 14: яркий желтый
    {0xFF, 0xFF, 0xFF} // 15: яркий белый
};

// Загрузка SCR файла
static gboolean load_scr_file(const char *filename) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        return FALSE;
    }

    // Проверка размера файла
    fseek(file, 0, SEEK_END);
    long file_size = ftell(file);
    fseek(file, 0, SEEK_SET);

    if (file_size != SCR_FILE_SIZE) {
        fclose(file);
        return FALSE;
    }

    // Чтение пиксельных данных
    size_t read = fread(scr_data.pixel_data, 1, SCR_PIXEL_DATA_SIZE, file);
    if (read != SCR_PIXEL_DATA_SIZE) {
        fclose(file);
        return FALSE;
    }

    // Чтение данных атрибутов
    read = fread(scr_data.attr_data, 1, SCR_ATTR_DATA_SIZE, file);
    if (read != SCR_ATTR_DATA_SIZE) {
        fclose(file);
        return FALSE;
    }

    fclose(file);
    scr_data.loaded = TRUE;
    return TRUE;
}

// Отрисовка SCR изображения
static gboolean on_draw(GtkWidget *widget, cairo_t *cr, gpointer user_data) {
    // Получение размеров области отрисовки
    int width = gtk_widget_get_allocated_width(widget);
    int height = gtk_widget_get_allocated_height(widget);

    // Заливка фона черным цветом
    cairo_set_source_rgb(cr, 0.0, 0.0, 0.0);
    cairo_rectangle(cr, 0, 0, width, height);
    cairo_fill(cr);

    if (!scr_data.loaded) {
        // Отрисовка сообщения, если файл не загружен
        cairo_set_source_rgb(cr, 0.5, 0.5, 0.5);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 24);
        cairo_move_to(cr, 120, 200);
        cairo_show_text(cr, "Файл не загружен");
        return FALSE;
    }

    // Масштаб для отображения (2x для лучшей видимости)
    double scale = 2.0;
    int img_width = SCR_WIDTH * scale;
    int img_height = SCR_HEIGHT * scale;

    // Вычисление смещения для центрирования
    double offset_x = (width - img_width) / 2.0;
    double offset_y = (height - img_height) / 2.0;

    // Смещение начала координат для центрирования
    cairo_translate(cr, offset_x, offset_y);
    
    // Применение масштаба
    cairo_scale(cr, scale, scale);

    // Отрисовка изображения
    for (int y = 0; y < SCR_HEIGHT; y++) {
        int attr_y = y / 8;  // Номер строки атрибутов (0-23)
        
        for (int x = 0; x < SCR_WIDTH; x++) {
            int attr_x = x / 8;  // Номер столбца атрибутов (0-31)
            int attr_index = attr_y * 32 + attr_x;
            uint8_t attr = scr_data.attr_data[attr_index];
            
            // Извлечение цветов из атрибута
            uint8_t ink = attr & 0x07;        // Младшие 3 бита - цвет переднего плана
            uint8_t paper = (attr >> 3) & 0x07; // Следующие 3 бита - цвет фона
            uint8_t bright = (attr >> 6) & 0x01; // Бит яркости
            
            // Добавление яркости к цветам
            if (bright) {
                ink += 8;
                paper += 8;
            }
            
            // Вычисление позиции пикселя в массиве данных
            // ZX Spectrum экран разделен на 3 зоны по 64 строки
            int zone = y / 64;                    // Зона (0-2)
            int row_in_zone = y % 64;             // Строка в зоне (0-63)
            int char_row = row_in_zone / 8;       // Строка символов в зоне (0-7)
            int pixel_row = row_in_zone % 8;      // Пиксельная строка внутри символа (0-7)
            int char_col = x / 8;                 // Столбец символов (0-31)
            
            // Формула: zone*2048 + pixel_row*256 + char_row*32 + char_col
            int byte_index = zone * 2048 + pixel_row * 256 + char_row * 32 + char_col;
            int bit_index = 7 - (x % 8);
            uint8_t pixel_byte = scr_data.pixel_data[byte_index];
            int pixel = (pixel_byte >> bit_index) & 0x01;
            
            // Выбор цвета в зависимости от значения пикселя
            uint8_t color_index = pixel ? ink : paper;
            
            // Установка цвета и отрисовка пикселя
            cairo_set_source_rgb(cr, 
                                 zx_colors[color_index].r / 255.0, 
                                 zx_colors[color_index].g / 255.0, 
                                 zx_colors[color_index].b / 255.0);
            cairo_rectangle(cr, x, y, 1, 1);
            cairo_fill(cr);
        }
    }

    return FALSE;
}

// Обработчик нажатия "Открыть"
void on_open_clicked(GtkMenuItem *menuitem, gpointer user_data) {
    GtkWidget *dialog;
    GtkFileChooserAction action = GTK_FILE_CHOOSER_ACTION_OPEN;
    gint res;

    dialog = gtk_file_chooser_dialog_new("Открыть SCR файл",
                                         main_window,
                                         action,
                                         "_Отмена", GTK_RESPONSE_CANCEL,
                                         "_Открыть", GTK_RESPONSE_ACCEPT,
                                         NULL);

    // Фильтр для SCR файлов
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, "ZX Spectrum SCR файлы");
    gtk_file_filter_add_pattern(filter, "*.scr");
    gtk_file_filter_add_pattern(filter, "*.SCR");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dialog), filter);

    res = gtk_dialog_run(GTK_DIALOG(dialog));
    if (res == GTK_RESPONSE_ACCEPT) {
        char *filename;
        GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
        filename = gtk_file_chooser_get_filename(chooser);

        if (load_scr_file(filename)) {
            // Перерисовка области отрисовки
            gtk_widget_queue_draw(drawing_area);
        } else {
            GtkWidget *error_dialog = gtk_message_dialog_new(main_window,
                                                             GTK_DIALOG_MODAL,
                                                             GTK_MESSAGE_ERROR,
                                                             GTK_BUTTONS_OK,
                                                             "Ошибка загрузки файла!");
            gtk_dialog_run(GTK_DIALOG(error_dialog));
            gtk_widget_destroy(error_dialog);
        }

        g_free(filename);
    }

    gtk_widget_destroy(dialog);
}

// Обработчик нажатия "Выход"
void on_quit_clicked(GtkMenuItem *menuitem, gpointer user_data) {
    gtk_main_quit();
}

// Обработчик закрытия окна
void on_window_destroy(GtkWidget *widget, gpointer user_data) {
    gtk_main_quit();
}

int main(int argc, char *argv[]) {
    GtkBuilder *builder;
    GError *error = NULL;
    const char *filename = NULL;

    // Инициализация GTK
    gtk_init(&argc, &argv);

    // Создание билдера и загрузка UI из файла
    builder = gtk_builder_new();
    if (!gtk_builder_add_from_file(builder, "scrview.ui", &error)) {
        g_warning("Ошибка загрузки UI файла: %s", error->message);
        g_error_free(error);
        return 1;
    }

    // Получение виджетов из билдера
    main_window = GTK_WINDOW(gtk_builder_get_object(builder, "main_window"));
    drawing_area = GTK_WIDGET(gtk_builder_get_object(builder, "drawing_area"));

    if (!main_window || !drawing_area) {
        g_warning("Не удалось получить виджеты из UI файла");
        return 1;
    }

    // Получение меню и установка подменю
    GtkWidget *file_menu_item = GTK_WIDGET(gtk_builder_get_object(builder, "file_menu_item"));
    GtkWidget *file_menu = GTK_WIDGET(gtk_builder_get_object(builder, "file_menu"));
    
    if (file_menu_item && file_menu) {
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(file_menu_item), file_menu);
    }
    
    // Подключение сигналов вручную
    GtkWidget *open_menu_item = GTK_WIDGET(gtk_builder_get_object(builder, "open_menu_item"));
    GtkWidget *quit_menu_item = GTK_WIDGET(gtk_builder_get_object(builder, "quit_menu_item"));
    
    if (!open_menu_item) {
        g_warning("Не удалось получить open_menu_item из UI файла");
    } else {
        g_signal_connect(open_menu_item, "activate", G_CALLBACK(on_open_clicked), NULL);
    }
    
    if (!quit_menu_item) {
        g_warning("Не удалось получить quit_menu_item из UI файла");
    } else {
        g_signal_connect(quit_menu_item, "activate", G_CALLBACK(on_quit_clicked), NULL);
    }
    
    g_signal_connect(main_window, "destroy", G_CALLBACK(on_window_destroy), NULL);

    // Подключение сигнала отрисовки
    g_signal_connect(drawing_area, "draw", G_CALLBACK(on_draw), NULL);

    // Обработка аргумента командной строки
    if (argc > 1) {
        filename = argv[1];
        if (!load_scr_file(filename)) {
            GtkWidget *error_dialog = gtk_message_dialog_new(main_window,
                                                             GTK_DIALOG_MODAL,
                                                             GTK_MESSAGE_ERROR,
                                                             GTK_BUTTONS_OK,
                                                             "Ошибка загрузки файла из командной строки!");
            gtk_dialog_run(GTK_DIALOG(error_dialog));
            gtk_widget_destroy(error_dialog);
        }
    }

    // Освобождение билдера
    g_object_unref(builder);

    // Показ окна
    gtk_widget_show_all(GTK_WIDGET(main_window));

    // Запуск главного цикла GTK
    gtk_main();

    return 0;
}
