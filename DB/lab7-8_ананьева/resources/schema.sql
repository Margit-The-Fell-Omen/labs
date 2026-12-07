CREATE TABLE publisher (
    publisher_id SERIAL PRIMARY KEY,
    name         TEXT NOT NULL,
    country      TEXT,
    phone        TEXT,
    address      TEXT
);

CREATE TABLE tariff (
    tariff_id              SERIAL PRIMARY KEY,
    name                   TEXT NOT NULL,
    price_per_day          NUMERIC(10, 2) NOT NULL CHECK (price_per_day >= 0),
    validity_period        INTEGER NOT NULL CHECK (validity_period > 0),
    max_simultaneous_disks INTEGER NOT NULL CHECK (max_simultaneous_disks > 0)
);

CREATE TABLE genre (
    genre_id        SERIAL PRIMARY KEY,
    name            TEXT NOT NULL,
    subgenre        TEXT,
    description     TEXT,
    age_restriction INTEGER NOT NULL DEFAULT 0 CHECK (age_restriction >= 0)
);

CREATE TABLE account (
    account_id        SERIAL PRIMARY KEY,
    login             TEXT NOT NULL UNIQUE,
    password_hash     TEXT NOT NULL,
    registration_date DATE NOT NULL DEFAULT CURRENT_DATE,
    status            TEXT NOT NULL DEFAULT 'активен'
        CHECK (status IN ('активен', 'заблокирован'))
);

CREATE TABLE client (
    client_id  SERIAL PRIMARY KEY,
    full_name  TEXT NOT NULL,
    email      TEXT,
    phone      TEXT,
    address    TEXT,
    tariff_id  INTEGER NOT NULL,
    account_id INTEGER,
    FOREIGN KEY (tariff_id) REFERENCES tariff(tariff_id)
        ON UPDATE CASCADE ON DELETE RESTRICT,
    FOREIGN KEY (account_id) REFERENCES account(account_id)
        ON UPDATE CASCADE ON DELETE SET NULL
);

CREATE TABLE film (
    film_id      SERIAL PRIMARY KEY,
    title        TEXT NOT NULL,
    release_year INTEGER NOT NULL CHECK (release_year BETWEEN 1888 AND 2100),
    duration     INTEGER NOT NULL CHECK (duration > 0),
    rating       NUMERIC(3, 1) CHECK (rating BETWEEN 0 AND 10),
    publisher_id INTEGER NOT NULL,
    FOREIGN KEY (publisher_id) REFERENCES publisher(publisher_id)
        ON UPDATE CASCADE ON DELETE RESTRICT
);

CREATE TABLE disk (
    disk_id          SERIAL PRIMARY KEY,
    media_type       TEXT NOT NULL,
    company          TEXT,
    rental_period    INTEGER NOT NULL CHECK (rental_period > 0),
    replacement_cost NUMERIC(10, 2) NOT NULL CHECK (replacement_cost >= 0),
    film_id          INTEGER NOT NULL,
    FOREIGN KEY (film_id) REFERENCES film(film_id)
        ON UPDATE CASCADE ON DELETE CASCADE
);

CREATE TABLE genre_film (
    genre_id INTEGER NOT NULL,
    film_id  INTEGER NOT NULL,
    PRIMARY KEY (genre_id, film_id),
    FOREIGN KEY (genre_id) REFERENCES genre(genre_id)
        ON UPDATE CASCADE ON DELETE CASCADE,
    FOREIGN KEY (film_id) REFERENCES film(film_id)
        ON UPDATE CASCADE ON DELETE CASCADE
);

CREATE TABLE disk_client (
    rental_id    SERIAL PRIMARY KEY,
    disk_id      INTEGER NOT NULL,
    client_id    INTEGER NOT NULL,
    rental_date  DATE NOT NULL DEFAULT CURRENT_DATE,
    due_date     DATE NOT NULL,
    return_date  DATE,
    status       TEXT NOT NULL DEFAULT 'выдан'
        CHECK (status IN ('выдан', 'возвращён')),
    rental_cost  NUMERIC(10, 2) NOT NULL DEFAULT 0 CHECK (rental_cost >= 0),
    late_fee     NUMERIC(10, 2) NOT NULL DEFAULT 0 CHECK (late_fee >= 0),
    CHECK (due_date >= rental_date),
    CHECK (return_date IS NULL OR return_date >= rental_date),
    FOREIGN KEY (disk_id) REFERENCES disk(disk_id)
        ON UPDATE CASCADE ON DELETE CASCADE,
    FOREIGN KEY (client_id) REFERENCES client(client_id)
        ON UPDATE CASCADE ON DELETE CASCADE
);

CREATE INDEX idx_client_tariff ON client(tariff_id);
CREATE INDEX idx_client_account ON client(account_id);
CREATE INDEX idx_film_publisher ON film(publisher_id);
CREATE INDEX idx_disk_film ON disk(film_id);
CREATE INDEX idx_genre_film_film ON genre_film(film_id);
CREATE INDEX idx_disk_client_client ON disk_client(client_id);
CREATE INDEX idx_disk_client_active ON disk_client(disk_id) WHERE return_date IS NULL;
CREATE INDEX idx_disk_client_due ON disk_client(due_date) WHERE return_date IS NULL;
