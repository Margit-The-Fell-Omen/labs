video_rental Admin — portable Windows build
===========================================

Файл video_rental_windows.exe является самодостаточным портативным
исполняемым файлом: при запуске он распаковывает приложение, Qt 6,
драйвер QPSQL и клиентскую библиотеку PostgreSQL во временный каталог,
запускает приложение и удаляет временные файлы после выхода.

Требуется только доступный сервер PostgreSQL. Параметры по умолчанию:
  host     127.0.0.1
  port     55432
  database video_rental
  user     video_rental
  password video_rental

Если PostgreSQL установлен с обычными настройками (порт 5432), запустите:

  video_rental_windows.exe --host 127.0.0.1 --port 5432 ^
      --dbname video_rental --user postgres --password ВАШ_ПАРОЛЬ

Параметры также можно задать переменными окружения:
  VIDEO_RENTAL_PG_HOST
  VIDEO_RENTAL_PG_PORT
  VIDEO_RENTAL_PG_DB
  VIDEO_RENTAL_PG_USER
  VIDEO_RENTAL_PG_PASSWORD

Проверка без открытия окна:

  video_rental_windows.exe --self-test

Код возврата 0 означает успешную проверку. Приложение создаёт схему
и демонстрационные данные при первом подключении к пустой базе.
