-- S-ERMS database schema (matches the INSERT in dashboards/node_red_flow.json)
-- Run once:  mysql -u root -p < sql/schema.sql

CREATE DATABASE IF NOT EXISTS er_data
    CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;

USE er_data;

CREATE TABLE IF NOT EXISTS patient_vitals (
    id          BIGINT AUTO_INCREMENT PRIMARY KEY,
    bed_id      VARCHAR(8)   NOT NULL,
    patient_id  VARCHAR(32)  NULL,
    profile     VARCHAR(32),
    state       VARCHAR(16),
    heart_rate  DECIMAL(5,1),
    spo2        DECIMAL(4,1),
    temperature DECIMAL(4,1),
    ts          DATETIME     NOT NULL,
    INDEX idx_bed_ts (bed_id, ts)
);
