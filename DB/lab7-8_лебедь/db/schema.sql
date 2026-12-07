-- Схема базы данных tax_administration (лабораторные работы №4, №7-8)
CREATE SCHEMA IF NOT EXISTS tax_administration;

CREATE TABLE IF NOT EXISTS tax_administration.tax_inspections (
    id           BIGSERIAL PRIMARY KEY,
    name         VARCHAR(255) NOT NULL,
    postal_code  VARCHAR(20),
    address      TEXT,
    phone_number VARCHAR(50) UNIQUE
);

CREATE TABLE IF NOT EXISTS tax_administration.employees (
    id            BIGSERIAL PRIMARY KEY,
    inspection_id BIGINT NOT NULL REFERENCES tax_administration.tax_inspections(id) ON DELETE CASCADE,
    full_name     VARCHAR(255) NOT NULL,
    position      VARCHAR(100),
    phone_number  VARCHAR(50),
    birth_date    DATE
);

CREATE TABLE IF NOT EXISTS tax_administration.taxpayers (
    id             BIGSERIAL PRIMARY KEY,
    inspection_id  BIGINT NOT NULL REFERENCES tax_administration.tax_inspections(id) ON DELETE CASCADE,
    name           VARCHAR(255) NOT NULL,
    phone_number   VARCHAR(50),
    ownership_type VARCHAR(100)
);

CREATE TABLE IF NOT EXISTS tax_administration.tax_returns (
    id              BIGSERIAL PRIMARY KEY,
    taxpayer_id     BIGINT NOT NULL REFERENCES tax_administration.taxpayers(id) ON DELETE CASCADE,
    employee_id     BIGINT NOT NULL REFERENCES tax_administration.employees(id) ON DELETE CASCADE,
    submission_date DATE NOT NULL,
    total_amount    NUMERIC(15, 2) NOT NULL CHECK (total_amount >= 0),
    status          VARCHAR(50) NOT NULL,
    income_details  TEXT
);

CREATE TABLE IF NOT EXISTS tax_administration.tax_assessments (
    id          BIGSERIAL PRIMARY KEY,
    return_id   BIGINT NOT NULL REFERENCES tax_administration.tax_returns(id) ON DELETE CASCADE,
    comment     TEXT,
    penalty     NUMERIC(15, 2) DEFAULT 0 CHECK (penalty >= 0),
    tax_amount  NUMERIC(15, 2) NOT NULL CHECK (tax_amount >= 0),
    filing_date DATE NOT NULL
);

CREATE TABLE IF NOT EXISTS tax_administration.payments (
    id             BIGSERIAL PRIMARY KEY,
    taxpayer_id    BIGINT NOT NULL REFERENCES tax_administration.taxpayers(id) ON DELETE CASCADE,
    payment_date   DATE NOT NULL,
    payment_amount NUMERIC(15, 2) NOT NULL CHECK (payment_amount > 0),
    currency       VARCHAR(3) NOT NULL,
    comment        TEXT
);

CREATE TABLE IF NOT EXISTS tax_administration.payment_distributions (
    id                 BIGSERIAL PRIMARY KEY,
    payment_id         BIGINT NOT NULL REFERENCES tax_administration.payments(id) ON DELETE CASCADE,
    assessment_id      BIGINT NOT NULL REFERENCES tax_administration.tax_assessments(id) ON DELETE CASCADE,
    payment_date       DATE NOT NULL,
    tax_name           VARCHAR(255) NOT NULL,
    kbk                VARCHAR(50) NOT NULL,
    distributed_amount NUMERIC(15, 2) NOT NULL CHECK (distributed_amount > 0)
);

CREATE TABLE IF NOT EXISTS tax_administration.payment_declarations (
    payment_id       BIGINT NOT NULL REFERENCES tax_administration.payments(id) ON DELETE CASCADE,
    return_id        BIGINT NOT NULL REFERENCES tax_administration.tax_returns(id) ON DELETE CASCADE,
    allocated_amount NUMERIC(15, 2) NOT NULL CHECK (allocated_amount > 0),
    link_date        DATE NOT NULL,
    PRIMARY KEY (payment_id, return_id)
);

CREATE INDEX IF NOT EXISTS idx_employees_inspection    ON tax_administration.employees(inspection_id);
CREATE INDEX IF NOT EXISTS idx_taxpayers_inspection    ON tax_administration.taxpayers(inspection_id);
CREATE INDEX IF NOT EXISTS idx_returns_taxpayer        ON tax_administration.tax_returns(taxpayer_id);
CREATE INDEX IF NOT EXISTS idx_returns_employee        ON tax_administration.tax_returns(employee_id);
CREATE INDEX IF NOT EXISTS idx_assessments_return      ON tax_administration.tax_assessments(return_id);
CREATE INDEX IF NOT EXISTS idx_payments_taxpayer       ON tax_administration.payments(taxpayer_id);
CREATE INDEX IF NOT EXISTS idx_distributions_payment   ON tax_administration.payment_distributions(payment_id);
CREATE INDEX IF NOT EXISTS idx_distributions_assessment ON tax_administration.payment_distributions(assessment_id);
CREATE INDEX IF NOT EXISTS idx_paydecls_return         ON tax_administration.payment_declarations(return_id);
