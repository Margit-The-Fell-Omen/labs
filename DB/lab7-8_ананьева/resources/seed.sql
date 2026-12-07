INSERT INTO publisher (publisher_id, name, country, phone, address) VALUES
(1, 'Warner Bros', 'США', '+1 (818) 954-6000', '4000 Warner Blvd, Burbank, CA'),
(2, 'Universal Pictures', 'США', '+1 (818) 777-1000', '100 Universal City Plaza, Universal City, CA'),
(3, 'Paramount Pictures', 'США', '+1 (323) 956-5000', '5555 Melrose Ave, Los Angeles, CA'),
(4, '20th Century Fox', 'США', '+1 (310) 369-1000', '10201 W Pico Blvd, Los Angeles, CA'),
(5, 'Columbia Pictures', 'США', '+1 (310) 244-4000', '10202 W Washington Blvd, Culver City, CA'),
(6, 'Мосфильм', 'Россия', '+7 (495) 143-90-00', 'ул. Мосфильмовская, 1, Москва'),
(7, 'StudioCanal', 'Франция', '+33 1 71 35 35 35', '1 Place du Spectacle, Paris'),
(8, 'Lionsgate', 'США', '+1 (310) 449-9200', '2700 Colorado Ave, Santa Monica, CA'),
(9, 'Netflix', 'США', '+1 (408) 540-3700', '121 Albright Way, Los Gatos, CA'),
(10, 'New Line Cinema', 'США', '+1 (310) 854-5811', '4000 Warner Blvd, Burbank, CA'),
(11, 'TriStar Pictures', 'США', '+1 (310) 244-7700', '10202 W Washington Blvd, Culver City, CA');

INSERT INTO tariff (tariff_id, name, price_per_day, validity_period, max_simultaneous_disks) VALUES
(1, 'Эконом', 300.00, 30, 1),
(2, 'Базовый', 500.00, 30, 2),
(3, 'Стандарт', 650.00, 60, 3),
(4, 'Комфорт', 750.00, 90, 3),
(5, 'VIP Золото', 800.00, 180, 5),
(6, 'VIP Платина', 1000.00, 365, 8),
(7, 'VIP Безлимит', 1500.00, 365, 10);

INSERT INTO genre (genre_id, name, subgenre, description, age_restriction) VALUES
(1, 'Фантастика', 'Космическая фантастика', 'Фильмы о будущем, науке и технологиях', 12),
(2, 'Комедия', 'Ситуационная комедия', 'Юмористические истории и забавные ситуации', 6),
(3, 'Драма', 'Психологическая драма', 'Серьёзные сюжеты о жизни человека', 16),
(4, 'Боевик', 'Экшен', 'Динамичные фильмы с погонями и схватками', 16),
(5, 'Детектив', 'Криминальный детектив', 'Расследования и поиск виновных', 16),
(6, 'Анимация', 'Рисованная анимация', 'Анимационные фильмы для любой аудитории', 0),
(7, 'Мультфильм', 'Семейный мультфильм', 'Мультфильмы для детей и семейного просмотра', 0),
(8, 'Криминал', 'Гангстерский фильм', 'Истории о преступном мире и его законах', 18),
(9, 'Военный', 'Исторический военный фильм', 'События войн и их последствия', 16),
(10, 'Триллер', 'Психологический триллер', 'Напряжённый сюжет и постоянное саспенс', 18),
(11, 'Ужасы', 'Мистические ужасы', 'Страшные истории и сверхъестественные явления', 18),
(12, 'Мелодрама', 'Романтическая мелодрама', 'Истории любви и сильных чувств', 12),
(13, 'Документальный', 'Научно-популярный', 'Реальные события, факты и исследования', 0),
(14, 'Фэнтези', 'Эпическое фэнтези', 'Магия, мифы и вымышленные миры', 12),
(15, 'Вестерн', 'Классический вестерн', 'Истории Дикого Запада и фронтира', 12),
(16, 'Мюзикл', 'Музыкальный фильм', 'Фильмы с музыкой, песнями и танцами', 0),
(17, 'Приключения', 'Приключенческий фильм', 'Путешествия, поиски и опасные странствия', 6),
(18, 'Спорт', 'Спортивная драма', 'Истории о спортсменах и победах', 6),
(19, 'Биография', 'Историческая биография', 'Жизнеописания известных людей', 12),
(20, 'Нуар', 'Классический нуар', 'Мрачная атмосфера и антигерои', 18);

INSERT INTO account (account_id, login, password_hash, registration_date, status) VALUES
(1, 'user1', 'sha256:5f4dcc3b5aa765d61d8327deb882cf99', '2025-01-12', 'активен'),
(2, 'user2', 'sha256:8d788b7e2f2b3a9c9b07b6b28f5d1a42', '2025-02-03', 'активен'),
(3, 'user3', 'sha256:2c624232cdd221771294dfbb310aca00', '2025-02-18', 'активен'),
(4, 'user4', 'sha256:9b74c9897bac770ffc029102a200c5de', '2025-03-05', 'активен'),
(5, 'user5', 'sha256:6f1ed002ab5595859014ebf0951522d9', '2025-03-21', 'активен'),
(6, 'user6', 'sha256:e4da3b7fbbce2345d7772b0674a318d5', '2025-04-08', 'активен'),
(7, 'user7', 'sha256:1679091c5a880faf6fb5e6087eb1b2dc', '2025-05-14', 'активен'),
(8, 'user8', 'sha256:8f14e45fceea167a5a36dedd4bea2543', '2025-06-02', 'активен'),
(9, 'user9', 'sha256:c9f0f895fb98ab9159f51fd0297e236d', '2025-07-19', 'заблокирован');

INSERT INTO client (client_id, full_name, email, phone, address, tariff_id, account_id) VALUES
(1, 'Иванов Иван Иванович', 'ivanov@mail.ru', '+375 29 111-11-11', 'г. Минск, ул. Ленина, 1', 3, 1),
(2, 'Смирнов Алексей Петрович', 'smirnov@mail.ru', '+375 29 222-22-22', 'г. Минск, ул. Победы, 2', 2, NULL),
(3, 'Голубев Николай Сергеевич', 'golubev@mail.ru', '+375 29 333-33-33', 'г. Минск, ул. Козлова, 3', 1, 2),
(4, 'Лебедев Александр Игоревич', 'lebedev@mail.ru', '+375 29 444-44-44', 'г. Минск, ул. Сурганова, 4', 4, 3),
(5, 'Новиков Павел Андреевич', 'novikov@mail.ru', '+375 29 555-55-55', 'г. Минск, пр-т Независимости, 5', 2, 4),
(6, 'Павлов Сергей Викторович', 'pavlov@mail.ru', '+375 29 666-66-66', 'г. Минск, ул. Богдановича, 6', 1, 5),
(7, 'Соколов Дмитрий Олегович', 'sokolov@mail.ru', '+375 29 777-77-77', 'г. Минск, ул. Кульман, 7', 3, 6),
(8, 'Морозова Анна Дмитриевна', 'morozova@mail.ru', '+375 29 888-88-88', 'г. Минск, ул. Немига, 8', 4, 7),
(9, 'Волкова Екатерина Павловна', 'volkova@mail.ru', '+375 29 999-99-99', 'г. Минск, ул. Октябрьская, 9', 2, 8),
(10, 'Кузнецов Михаил Юрьевич', 'kuznetsov@mail.ru', '+375 29 000-00-00', 'г. Минск, ул. Притыцкого, 10', 1, 9);

INSERT INTO film (film_id, title, release_year, duration, rating, publisher_id) VALUES
(1, 'Матрица', 1999, 136, 8.7, 1),
(2, 'Парк Юрского периода', 1993, 127, 8.2, 2),
(3, 'Титаник', 1997, 194, 7.9, 3),
(4, 'Иван Васильевич меняет профессию', 1973, 93, 8.8, 6),
(5, 'Доктор Кто', 2005, 45, 8.1, 7),
(6, 'Пятый элемент', 1997, 126, 7.7, 5),
(7, 'Голодные игры', 2012, 142, 7.2, 8),
(8, 'Ирландец', 2019, 209, 7.8, 9),
(9, 'Крестный отец', 1972, 175, 9.2, 3),
(10, 'Интерстеллар', 2014, 169, 8.6, 1),
(11, 'Начало', 2010, 148, 8.8, 1),
(12, 'Бойцовский клуб', 1999, 139, 8.8, 4),
(13, 'Список Шиндлера', 1993, 195, 8.9, 2),
(14, 'Гарри Поттер и философский камень', 2001, 152, 7.6, 1),
(15, 'Властелин колец: Братство Кольца', 2001, 178, 8.9, 10),
(16, 'Один дома', 1990, 103, 7.7, 4),
(17, 'Назад в будущее', 1985, 116, 8.5, 2),
(18, 'Терминатор 2: Судный день', 1991, 137, 8.6, 11),
(19, 'Люди в чёрном', 1997, 98, 7.8, 5),
(20, 'История игрушек', 1995, 81, 8.3, 5);

INSERT INTO disk (disk_id, media_type, company, rental_period, replacement_cost, film_id) VALUES
(1, 'Blu-ray', 'Warner Bros', 14, 1200.00, 1),
(2, 'DVD', 'Universal Pictures', 14, 900.00, 2),
(3, 'Blu-ray', 'Paramount Pictures', 21, 1200.00, 3),
(4, 'DVD', 'Мосфильм', 7, 400.00, 4),
(5, 'DVD', 'StudioCanal', 14, 600.00, 5),
(6, 'Blu-ray', 'Columbia Pictures', 14, 700.00, 6),
(7, 'Blu-ray', 'Lionsgate', 21, 700.00, 7),
(8, '4K UHD', 'Netflix', 30, 500.00, 8),
(9, 'Blu-ray', 'Paramount Pictures', 21, 800.00, 9),
(10, '4K UHD', 'Warner Bros', 30, 800.00, 10),
(11, 'Blu-ray', 'Warner Bros', 21, 700.00, 11),
(12, 'DVD', '20th Century Fox', 14, 350.00, 12),
(13, 'Blu-ray', 'Universal Pictures', 21, 450.00, 13),
(14, '4K UHD', 'Warner Bros', 30, 500.00, 14),
(15, 'Blu-ray', 'New Line Cinema', 21, 550.00, 15),
(16, 'DVD', '20th Century Fox', 7, 350.00, 16),
(17, 'DVD', 'Universal Pictures', 14, 450.00, 17),
(18, 'Blu-ray', 'TriStar Pictures', 14, 500.00, 18),
(19, 'DVD', 'Columbia Pictures', 14, 400.00, 19),
(20, 'DVD', 'Columbia Pictures', 7, 300.00, 20);

INSERT INTO genre_film (genre_id, film_id) VALUES
(1, 5),
(1, 6),
(2, 4),
(2, 17),
(2, 19),
(2, 20),
(3, 12),
(3, 13),
(3, 14),
(3, 15),
(4, 7),
(5, 8),
(5, 12),
(6, 20),
(7, 20),
(8, 8),
(8, 9),
(9, 13);

INSERT INTO disk_client
    (rental_id, disk_id, client_id, rental_date, due_date, return_date,
     status, rental_cost, late_fee)
VALUES
(1, 5, 3, CURRENT_DATE - 10, CURRENT_DATE - 3, NULL, 'выдан', 4200.00, 0),
(2, 7, 4, CURRENT_DATE - 2, CURRENT_DATE + 19, NULL, 'выдан', 15750.00, 0),
(3, 8, 5, CURRENT_DATE - 40, CURRENT_DATE - 10, CURRENT_DATE - 12, 'возвращён', 15000.00, 0),
(4, 6, 6, CURRENT_DATE - 30, CURRENT_DATE - 16, CURRENT_DATE - 15, 'возвращён', 9800.00, 0),
(5, 9, 2, CURRENT_DATE - 20, CURRENT_DATE - 8, CURRENT_DATE - 7, 'возвращён', 16000.00, 0);

SELECT setval(pg_get_serial_sequence('publisher', 'publisher_id'),
              COALESCE(MAX(publisher_id), 1)) FROM publisher;
SELECT setval(pg_get_serial_sequence('tariff', 'tariff_id'),
              COALESCE(MAX(tariff_id), 1)) FROM tariff;
SELECT setval(pg_get_serial_sequence('genre', 'genre_id'),
              COALESCE(MAX(genre_id), 1)) FROM genre;
SELECT setval(pg_get_serial_sequence('account', 'account_id'),
              COALESCE(MAX(account_id), 1)) FROM account;
SELECT setval(pg_get_serial_sequence('client', 'client_id'),
              COALESCE(MAX(client_id), 1)) FROM client;
SELECT setval(pg_get_serial_sequence('film', 'film_id'),
              COALESCE(MAX(film_id), 1)) FROM film;
SELECT setval(pg_get_serial_sequence('disk', 'disk_id'),
              COALESCE(MAX(disk_id), 1)) FROM disk;
SELECT setval(pg_get_serial_sequence('disk_client', 'rental_id'),
              COALESCE(MAX(rental_id), 1)) FROM disk_client;
