#include "querycatalog.h"

#include <QHash>

QStringList tableNames()
{
    return {
        QStringLiteral("publisher"),
        QStringLiteral("tariff"),
        QStringLiteral("genre"),
        QStringLiteral("account"),
        QStringLiteral("client"),
        QStringLiteral("film"),
        QStringLiteral("disk"),
        QStringLiteral("genre_film"),
        QStringLiteral("disk_client")
    };
}

QString tableTitle(const QString &table)
{
    static const QHash<QString, QString> titles = {
        {QStringLiteral("publisher"), QStringLiteral("Издатели")},
        {QStringLiteral("tariff"), QStringLiteral("Тарифы")},
        {QStringLiteral("genre"), QStringLiteral("Жанры")},
        {QStringLiteral("account"), QStringLiteral("Учётные записи")},
        {QStringLiteral("client"), QStringLiteral("Клиенты")},
        {QStringLiteral("film"), QStringLiteral("Фильмы")},
        {QStringLiteral("disk"), QStringLiteral("Диски")},
        {QStringLiteral("genre_film"), QStringLiteral("Жанры фильмов")},
        {QStringLiteral("disk_client"), QStringLiteral("Аренды дисков")}
    };
    return titles.value(table, table);
}

QString tableDescription(const QString &table)
{
    static const QHash<QString, QString> descriptions = {
        {QStringLiteral("publisher"), QStringLiteral("Издатели и страны выпуска фильмов")},
        {QStringLiteral("tariff"), QStringLiteral("Тарифные планы проката и их условия")},
        {QStringLiteral("genre"), QStringLiteral("Справочник жанров и возрастных ограничений")},
        {QStringLiteral("account"), QStringLiteral("Учётные записи пользователей сервиса")},
        {QStringLiteral("client"), QStringLiteral("Карточки клиентов и привязка к тарифам")},
        {QStringLiteral("film"), QStringLiteral("Каталог фильмов и их издателей")},
        {QStringLiteral("disk"), QStringLiteral("Физические носители и стоимость замены")},
        {QStringLiteral("genre_film"), QStringLiteral("Связь «многие ко многим» между жанрами и фильмами")},
        {QStringLiteral("disk_client"), QStringLiteral("История аренды дисков, сроки, стоимость и пеня")}
    };
    return descriptions.value(table, QStringLiteral("Таблица базы данных video_rental"));
}

QString columnTitle(const QString &table, const QString &column)
{
    static const QHash<QString, QHash<QString, QString>> titles = {
        {QStringLiteral("publisher"), {
            {QStringLiteral("publisher_id"), QStringLiteral("ID")},
            {QStringLiteral("name"), QStringLiteral("Издатель")},
            {QStringLiteral("country"), QStringLiteral("Страна")},
            {QStringLiteral("phone"), QStringLiteral("Телефон")},
            {QStringLiteral("address"), QStringLiteral("Адрес")}
        }},
        {QStringLiteral("tariff"), {
            {QStringLiteral("tariff_id"), QStringLiteral("ID")},
            {QStringLiteral("name"), QStringLiteral("Тариф")},
            {QStringLiteral("price_per_day"), QStringLiteral("Цена за сутки, BYN")},
            {QStringLiteral("validity_period"), QStringLiteral("Срок, дней")},
            {QStringLiteral("max_simultaneous_disks"), QStringLiteral("Макс. дисков")}
        }},
        {QStringLiteral("genre"), {
            {QStringLiteral("genre_id"), QStringLiteral("ID")},
            {QStringLiteral("name"), QStringLiteral("Жанр")},
            {QStringLiteral("subgenre"), QStringLiteral("Поджанр")},
            {QStringLiteral("description"), QStringLiteral("Описание")},
            {QStringLiteral("age_restriction"), QStringLiteral("Возраст, +")}
        }},
        {QStringLiteral("account"), {
            {QStringLiteral("account_id"), QStringLiteral("ID")},
            {QStringLiteral("login"), QStringLiteral("Логин")},
            {QStringLiteral("password_hash"), QStringLiteral("Хеш пароля")},
            {QStringLiteral("registration_date"), QStringLiteral("Дата регистрации")},
            {QStringLiteral("status"), QStringLiteral("Статус")}
        }},
        {QStringLiteral("client"), {
            {QStringLiteral("client_id"), QStringLiteral("ID")},
            {QStringLiteral("full_name"), QStringLiteral("ФИО")},
            {QStringLiteral("email"), QStringLiteral("E-mail")},
            {QStringLiteral("phone"), QStringLiteral("Телефон")},
            {QStringLiteral("address"), QStringLiteral("Адрес")},
            {QStringLiteral("tariff_id"), QStringLiteral("ID тарифа")},
            {QStringLiteral("account_id"), QStringLiteral("ID учётной записи")}
        }},
        {QStringLiteral("film"), {
            {QStringLiteral("film_id"), QStringLiteral("ID")},
            {QStringLiteral("title"), QStringLiteral("Фильм")},
            {QStringLiteral("release_year"), QStringLiteral("Год")},
            {QStringLiteral("duration"), QStringLiteral("Минут")},
            {QStringLiteral("rating"), QStringLiteral("Рейтинг")},
            {QStringLiteral("publisher_id"), QStringLiteral("ID издателя")}
        }},
        {QStringLiteral("disk"), {
            {QStringLiteral("disk_id"), QStringLiteral("ID")},
            {QStringLiteral("media_type"), QStringLiteral("Носитель")},
            {QStringLiteral("company"), QStringLiteral("Компания")},
            {QStringLiteral("rental_period"), QStringLiteral("Срок проката, дней")},
            {QStringLiteral("replacement_cost"), QStringLiteral("Стоимость замены, BYN")},
            {QStringLiteral("film_id"), QStringLiteral("ID фильма")}
        }},
        {QStringLiteral("genre_film"), {
            {QStringLiteral("genre_id"), QStringLiteral("ID жанра")},
            {QStringLiteral("film_id"), QStringLiteral("ID фильма")}
        }},
        {QStringLiteral("disk_client"), {
            {QStringLiteral("rental_id"), QStringLiteral("ID аренды")},
            {QStringLiteral("disk_id"), QStringLiteral("ID диска")},
            {QStringLiteral("client_id"), QStringLiteral("ID клиента")},
            {QStringLiteral("rental_date"), QStringLiteral("Дата выдачи")},
            {QStringLiteral("due_date"), QStringLiteral("Срок возврата")},
            {QStringLiteral("return_date"), QStringLiteral("Дата возврата")},
            {QStringLiteral("status"), QStringLiteral("Статус")},
            {QStringLiteral("rental_cost"), QStringLiteral("Стоимость, BYN")},
            {QStringLiteral("late_fee"), QStringLiteral("Пеня, BYN")}
        }}
    };

    const auto tableIt = titles.constFind(table);
    if (tableIt != titles.constEnd()) {
        const auto columnIt = tableIt->constFind(column);
        if (columnIt != tableIt->constEnd())
            return *columnIt;
    }

    QString fallback = column;
    fallback.replace(QLatin1Char('_'), QLatin1Char(' '));
    if (!fallback.isEmpty())
        fallback[0] = fallback[0].toUpper();
    return fallback;
}

QString queryLabTitle(const QString &lab)
{
    if (lab == QStringLiteral("ЛР5"))
        return QStringLiteral("Запросы лабораторной работы №5");
    if (lab == QStringLiteral("ЛР6"))
        return QStringLiteral("Запросы лабораторной работы №6");
    return QStringLiteral("Дополнительные запросы");
}

QVector<QueryDefinition> queryCatalog()
{
    return {
        {
            QStringLiteral("L5-1"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Тарифы дороже 800"),
            QStringLiteral("Название и цена за сутки тарифов с ценой не ниже 800, сортировка по названию."),
            QStringLiteral(
                "SELECT name, price_per_day\n"
                "FROM tariff\n"
                "WHERE price_per_day >= 800\n"
                "ORDER BY name;"),
            {QStringLiteral("Тариф"), QStringLiteral("Цена за сутки, BYN")}
        },
        {
            QStringLiteral("L5-2"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Фильмы и издатели"),
            QStringLiteral("Внутреннее соединение таблиц film и publisher по внешнему ключу publisher_id."),
            QStringLiteral(
                "SELECT f.title, p.name AS publisher\n"
                "FROM film f\n"
                "JOIN publisher p ON f.publisher_id = p.publisher_id\n"
                "ORDER BY f.title;"),
            {QStringLiteral("Фильм"), QStringLiteral("Издатель")}
        },
        {
            QStringLiteral("L5-3"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Диски, фильмы и страны"),
            QStringLiteral("Соединение трёх таблиц: disk → film → publisher. Показаны носитель, фильм и страна издателя."),
            QStringLiteral(
                "SELECT d.media_type, f.title, p.country\n"
                "FROM disk d\n"
                "JOIN film f ON d.film_id = f.film_id\n"
                "JOIN publisher p ON f.publisher_id = p.publisher_id\n"
                "ORDER BY f.title;"),
            {QStringLiteral("Носитель"), QStringLiteral("Фильм"), QStringLiteral("Страна издателя")}
        },
        {
            QStringLiteral("L5-4"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Клиенты и учётные записи"),
            QStringLiteral("Левое внешнее соединение: сохраняются все клиенты, включая Смирнова Алексея без учётной записи."),
            QStringLiteral(
                "SELECT c.full_name, a.login\n"
                "FROM client c\n"
                "LEFT JOIN account a ON a.account_id = c.account_id\n"
                "ORDER BY c.full_name;"),
            {QStringLiteral("Клиент"), QStringLiteral("Логин")}
        },
        {
            QStringLiteral("L5-5"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Жанры и их фильмы"),
            QStringLiteral("Правое внешнее соединение: выводятся все жанры, в том числе не назначенные ни одному фильму."),
            QStringLiteral(
                "SELECT ge.name AS genre, gf.film_id\n"
                "FROM genre_film gf\n"
                "RIGHT JOIN genre ge ON ge.genre_id = gf.genre_id\n"
                "ORDER BY ge.name, gf.film_id;"),
            {QStringLiteral("Жанр"), QStringLiteral("ID фильма")}
        },
        {
            QStringLiteral("L5-6"),
            QStringLiteral("ЛР5"),
            QStringLiteral("Аренды: клиент и фильм"),
            QStringLiteral("Соединение пяти таблиц, BETWEEN по стоимости замены и IN по жанрам. Результат упорядочен по клиенту."),
            QStringLiteral(
                "SELECT c.full_name, f.title, d.replacement_cost\n"
                "FROM client c\n"
                "JOIN disk_client dc ON dc.client_id = c.client_id\n"
                "JOIN disk d ON d.disk_id = dc.disk_id\n"
                "JOIN film f ON f.film_id = d.film_id\n"
                "JOIN genre_film gf ON gf.film_id = f.film_id\n"
                "JOIN genre ge ON ge.genre_id = gf.genre_id\n"
                "WHERE d.replacement_cost BETWEEN 500 AND 1000\n"
                "  AND ge.name IN ('Фантастика', 'Криминал', 'Боевик')\n"
                "ORDER BY c.full_name, d.replacement_cost;"),
            {QStringLiteral("Клиент"), QStringLiteral("Фильм"), QStringLiteral("Стоимость замены")}
        },
        {
            QStringLiteral("L6-1"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Фильмы с дорогими дисками"),
            QStringLiteral("Подзапрос с оператором IN: фильмы, для которых есть диск со стоимостью замены больше 800."),
            QStringLiteral(
                "SELECT f.title\n"
                "FROM film f\n"
                "WHERE f.film_id IN (\n"
                "    SELECT d.film_id\n"
                "    FROM disk d\n"
                "    WHERE d.replacement_cost > 800\n"
                ")\n"
                "ORDER BY f.title;"),
            {QStringLiteral("Фильм")}
        },
        {
            QStringLiteral("L6-2"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Диски дороже среднего"),
            QStringLiteral("Скалярный подзапрос AVG: диски, стоимость замены которых выше средней по всем дискам."),
            QStringLiteral(
                "SELECT d.disk_id, f.title, d.replacement_cost\n"
                "FROM disk d\n"
                "JOIN film f ON f.film_id = d.film_id\n"
                "WHERE d.replacement_cost > (\n"
                "    SELECT AVG(replacement_cost) FROM disk\n"
                ")\n"
                "ORDER BY d.replacement_cost DESC, f.title;"),
            {QStringLiteral("ID диска"), QStringLiteral("Фильм"), QStringLiteral("Стоимость замены")}
        },
        {
            QStringLiteral("L6-3"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Итоги по дискам"),
            QStringLiteral("Агрегатные функции без группировки: количество дисков, средняя, минимальная и максимальная стоимость."),
            QStringLiteral(
                "SELECT COUNT(*) AS disks_count,\n"
                "       AVG(replacement_cost) AS avg_cost,\n"
                "       MIN(replacement_cost) AS min_cost,\n"
                "       MAX(replacement_cost) AS max_cost\n"
                "FROM disk;"),
            {QStringLiteral("Количество дисков"), QStringLiteral("Средняя стоимость"),
             QStringLiteral("Минимум"), QStringLiteral("Максимум")}
        },
        {
            QStringLiteral("L6-4"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Издатели с двумя фильмами"),
            QStringLiteral("GROUP BY и HAVING: для каждого издателя подсчитаны фильмы и средняя стоимость дисков; остаются издатели с двумя и более фильмами."),
            QStringLiteral(
                "SELECT p.name AS publisher,\n"
                "       COUNT(DISTINCT f.film_id) AS films_count,\n"
                "       AVG(d.replacement_cost) AS avg_cost\n"
                "FROM publisher p\n"
                "JOIN film f ON f.publisher_id = p.publisher_id\n"
                "JOIN disk d ON d.film_id = f.film_id\n"
                "GROUP BY p.publisher_id, p.name\n"
                "HAVING COUNT(DISTINCT f.film_id) >= 2\n"
                "ORDER BY p.name;"),
            {QStringLiteral("Издатель"), QStringLiteral("Фильмов"), QStringLiteral("Средняя стоимость")}
        },
        {
            QStringLiteral("L6-5"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Жанры с высокой средней стоимостью"),
            QStringLiteral("Производная таблица в предложении FROM: средняя стоимость замены дисков по жанрам больше 600."),
            QStringLiteral(
                "SELECT stats.genre, stats.avg_cost\n"
                "FROM (\n"
                "    SELECT g.name AS genre, AVG(d.replacement_cost) AS avg_cost\n"
                "    FROM genre g\n"
                "    JOIN genre_film gf ON gf.genre_id = g.genre_id\n"
                "    JOIN disk d ON d.film_id = gf.film_id\n"
                "    GROUP BY g.genre_id, g.name\n"
                ") AS stats\n"
                "WHERE stats.avg_cost > 600\n"
                "ORDER BY stats.avg_cost DESC, stats.genre;"),
            {QStringLiteral("Жанр"), QStringLiteral("Средняя стоимость")}
        },
        {
            QStringLiteral("L6-6"),
            QStringLiteral("ЛР6"),
            QStringLiteral("Отбор фильмов операциями над множествами"),
            QStringLiteral("UNION, INTERSECT и EXCEPT: фильмы жанров Фантастика или Боевик со стоимостью диска 500–1000, выпущенные не раньше 2000 года."),
            QStringLiteral(
                "(SELECT f.title FROM film f\n"
                " JOIN genre_film gf ON gf.film_id = f.film_id\n"
                " JOIN genre g ON g.genre_id = gf.genre_id\n"
                " WHERE g.name = 'Фантастика'\n"
                " UNION\n"
                " SELECT f.title FROM film f\n"
                " JOIN genre_film gf ON gf.film_id = f.film_id\n"
                " JOIN genre g ON g.genre_id = gf.genre_id\n"
                " WHERE g.name = 'Боевик')\n"
                "INTERSECT\n"
                "(SELECT f.title FROM film f\n"
                " JOIN disk d ON d.film_id = f.film_id\n"
                " WHERE d.replacement_cost BETWEEN 500 AND 1000)\n"
                "EXCEPT\n"
                "(SELECT f.title FROM film f\n"
                " WHERE f.release_year < 2000)\n"
                "ORDER BY 1;"),
            {QStringLiteral("Фильм")}
        },
        {
            QStringLiteral("E-1"),
            QStringLiteral("ДОП"),
            QStringLiteral("Самые дорогие диски"),
            QStringLiteral("Дополнительный запрос: пять дисков с наибольшей стоимостью замены."),
            QStringLiteral(
                "SELECT f.title, d.media_type, d.replacement_cost\n"
                "FROM disk d\n"
                "JOIN film f ON f.film_id = d.film_id\n"
                "ORDER BY d.replacement_cost DESC, f.title\n"
                "LIMIT 5;"),
            {QStringLiteral("Фильм"), QStringLiteral("Носитель"), QStringLiteral("Стоимость замены")}
        },
        {
            QStringLiteral("E-2"),
            QStringLiteral("ДОП"),
            QStringLiteral("Клиенты по тарифам"),
            QStringLiteral("Дополнительный запрос: количество клиентов на каждом тарифе, включая тарифы без клиентов."),
            QStringLiteral(
                "SELECT t.name AS tariff, COUNT(c.client_id) AS clients_count\n"
                "FROM tariff t\n"
                "LEFT JOIN client c ON c.tariff_id = t.tariff_id\n"
                "GROUP BY t.tariff_id, t.name\n"
                "ORDER BY clients_count DESC, t.name;"),
            {QStringLiteral("Тариф"), QStringLiteral("Клиентов")}
        },
        {
            QStringLiteral("E-3"),
            QStringLiteral("ДОП"),
            QStringLiteral("Активность клиентов"),
            QStringLiteral("Дополнительный запрос: сколько дисков арендовал каждый клиент."),
            QStringLiteral(
                "SELECT c.full_name, COUNT(dc.disk_id) AS disks_count\n"
                "FROM client c\n"
                "LEFT JOIN disk_client dc ON dc.client_id = c.client_id\n"
                "GROUP BY c.client_id, c.full_name\n"
                "ORDER BY disks_count DESC, c.full_name;"),
            {QStringLiteral("Клиент"), QStringLiteral("Арендовано дисков")}
        }
    };
}

const QueryDefinition *findQuery(const QString &id)
{
    static const QVector<QueryDefinition> catalog = queryCatalog();
    for (const QueryDefinition &query : catalog) {
        if (query.id == id)
            return &query;
    }
    return nullptr;
}
