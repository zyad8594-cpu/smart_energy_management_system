CREATE TABLE users (
    user_id INT PRIMARY KEY AUTO_INCREMENT,
    username VARCHAR(50) UNIQUE NOT NULL,
    password VARCHAR(255) NOT NULL,
    full_name VARCHAR(100) NOT NULL,
    email VARCHAR(100) UNIQUE,
    phone VARCHAR(20),
    user_type ENUM('admin', 'customer') DEFAULT 'customer',
    meter_id VARCHAR(50) UNIQUE,
    address TEXT,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    status ENUM('active', 'inactive', 'suspended') DEFAULT 'active',
    INDEX idx_user_type (user_type),
    INDEX idx_meter_id (meter_id)
);



CREATE TABLE meters (
    meter_id VARCHAR(50) PRIMARY KEY,
    user_id INT,
    installation_date DATE NOT NULL,
    location VARCHAR(200),
    max_current_limit DECIMAL(10,2) DEFAULT 30.00,
    max_power_limit DECIMAL(10,2) DEFAULT 6600.00, -- 220V * 30A
    voltage_rating DECIMAL(10,2) DEFAULT 220.00,
    current_rating DECIMAL(10,2) DEFAULT 30.00,
    relay_status ENUM('ON', 'OFF') DEFAULT 'ON',
    last_maintenance DATE,
    FOREIGN KEY (user_id) REFERENCES users(user_id) ON DELETE SET NULL
);



CREATE TABLE energy_readings (
    reading_id BIGINT PRIMARY KEY AUTO_INCREMENT,
    meter_id VARCHAR(50) NOT NULL,
    timestamp DATETIME NOT NULL,
    voltage DECIMAL(10,2) NOT NULL, -- بالفولت
    current DECIMAL(10,2) NOT NULL, -- بالأمبير
    active_power DECIMAL(10,2) NOT NULL, -- بالواط
    apparent_power DECIMAL(10,2) NOT NULL, -- بالفولت-أمبير
    power_factor DECIMAL(4,3) NOT NULL,
    frequency DECIMAL(5,2) NOT NULL, -- بالهيرتز
    energy_kwh DECIMAL(15,5) NOT NULL, -- بالكيلوواط ساعة
    temperature DECIMAL(5,2), -- درجة الحرارة (اختياري)
    reading_interval ENUM('instant', '5min', '15min', 'hourly', 'daily') DEFAULT 'instant',
    FOREIGN KEY (meter_id) REFERENCES meters(meter_id),
    INDEX idx_meter_time (meter_id, timestamp),
    INDEX idx_timestamp (timestamp)
);




CREATE TABLE tariffs (
    tariff_id INT PRIMARY KEY AUTO_INCREMENT,
    tariff_name VARCHAR(100) NOT NULL,
    base_rate DECIMAL(10,4) NOT NULL, -- سعر الكيلوواط ساعة الأساسي
    peak_rate DECIMAL(10,4), -- سعر الذروة
    off_peak_rate DECIMAL(10,4), -- سعر خارج الذروة
    peak_start TIME DEFAULT '17:00:00',
    peak_end TIME DEFAULT '22:00:00',
    fixed_charge DECIMAL(10,2) DEFAULT 0.00, -- رسوم ثابتة
    tax_percentage DECIMAL(5,2) DEFAULT 0.00, -- نسبة الضريبة
    effective_date DATE NOT NULL,
    expiry_date DATE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    INDEX idx_dates (effective_date, expiry_date)
);




CREATE TABLE bills (
    bill_id INT PRIMARY KEY AUTO_INCREMENT,
    user_id INT NOT NULL,
    meter_id VARCHAR(50) NOT NULL,
    billing_month DATE NOT NULL,
    previous_reading DECIMAL(15,5) NOT NULL,
    current_reading DECIMAL(15,5) NOT NULL,
    consumption_kwh DECIMAL(10,2) NOT NULL,
    tariff_id INT NOT NULL,
    base_amount DECIMAL(10,2) NOT NULL,
    peak_amount DECIMAL(10,2) DEFAULT 0.00,
    off_peak_amount DECIMAL(10,2) DEFAULT 0.00,
    fixed_charge DECIMAL(10,2) DEFAULT 0.00,
    tax_amount DECIMAL(10,2) DEFAULT 0.00,
    total_amount DECIMAL(10,2) NOT NULL,
    due_date DATE NOT NULL,
    payment_status ENUM('paid', 'unpaid', 'overdue', 'partial') DEFAULT 'unpaid',
    payment_date DATE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (user_id) REFERENCES users(user_id),
    FOREIGN KEY (meter_id) REFERENCES meters(meter_id),
    FOREIGN KEY (tariff_id) REFERENCES tariffs(tariff_id),
    UNIQUE KEY unique_billing (user_id, billing_month),
    INDEX idx_status (payment_status),
    INDEX idx_due_date (due_date)
);




CREATE TABLE alerts (
    alert_id INT PRIMARY KEY AUTO_INCREMENT,
    user_id INT NOT NULL,
    meter_id VARCHAR(50) NOT NULL,
    alert_type ENUM(
        'over_current',
        'over_power',
        'high_consumption',
        'payment_due',
        'payment_overdue',
        'disconnection_warning',
        'reconnection',
        'maintenance'
    ) NOT NULL,
    alert_message TEXT NOT NULL,
    alert_level ENUM('info', 'warning', 'danger') DEFAULT 'warning',
    reading_value DECIMAL(10,2),
    threshold_value DECIMAL(10,2),
    acknowledged BOOLEAN DEFAULT FALSE,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    FOREIGN KEY (user_id) REFERENCES users(user_id),
    FOREIGN KEY (meter_id) REFERENCES meters(meter_id),
    INDEX idx_user_alert (user_id, acknowledged),
    INDEX idx_created (created_at)
);