-- ============================================================
-- Sistema de Gestión de un Laboratorio de Mecatrónica
-- Esquema de base de datos (SQLite)
-- Ejecutar con PRAGMA foreign_keys = ON en CADA conexión.
-- Todas las sentencias usan IF NOT EXISTS: se puede ejecutar
-- en cada arranque del programa sin errores.
-- Las cantidades se guardan como enteros en milésimas
-- (2.500 unidades = 2500).
-- ============================================================

PRAGMA foreign_keys = ON;

-- ---------- EQUIPOS ----------
CREATE TABLE IF NOT EXISTS equipos (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  nombre TEXT NOT NULL CHECK (length(trim(nombre)) > 0),
  tipo TEXT NOT NULL CHECK (tipo IN ('Robot','Cobot','PLC','Impresora 3D','Otro')),
  marca TEXT,
  modelo TEXT,
  numero_serie TEXT UNIQUE COLLATE NOCASE
    CHECK (numero_serie IS NULL OR length(trim(numero_serie)) > 0),
  ubicacion TEXT,
  fecha_adquisicion TEXT
    CHECK (fecha_adquisicion IS NULL OR date(fecha_adquisicion) IS fecha_adquisicion),
  estado TEXT NOT NULL DEFAULT 'Operativo'
    CHECK (estado IN ('Operativo','En mantenimiento','Fuera de servicio')),
  observaciones TEXT,
  fecha_actualizacion TEXT NOT NULL DEFAULT (datetime('now','localtime'))
);

-- ---------- PRODUCTOS ----------
CREATE TABLE IF NOT EXISTS productos (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  codigo TEXT NOT NULL UNIQUE COLLATE NOCASE CHECK (length(trim(codigo)) > 0),
  nombre TEXT NOT NULL CHECK (length(trim(nombre)) > 0),
  categoria TEXT NOT NULL CHECK (categoria IN ('Sensor','Microcontrolador','Motor',
    'Resistencia','Condensador','Cable','Actuador','Controlador o driver',
    'Herramienta','Material eléctrico','Otro')),
  descripcion TEXT,
  cantidad_milesimas INTEGER NOT NULL DEFAULT 0 CHECK (cantidad_milesimas >= 0),
  unidad TEXT NOT NULL CHECK (unidad IN ('Pieza','Metro','Gramo','Kilogramo',
    'Litro','Rollo','Paquete')),
  stock_minimo_milesimas INTEGER NOT NULL DEFAULT 0 CHECK (stock_minimo_milesimas >= 0),
  ubicacion TEXT,
  CHECK (unidad NOT IN ('Pieza','Rollo','Paquete')
         OR (cantidad_milesimas % 1000 = 0 AND stock_minimo_milesimas % 1000 = 0))
);

-- ---------- MANTENIMIENTOS ----------
CREATE TABLE IF NOT EXISTS mantenimientos (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  equipo_id INTEGER NOT NULL REFERENCES equipos(id) ON DELETE RESTRICT,
  fecha TEXT NOT NULL CHECK (date(fecha) IS fecha),
  tipo TEXT NOT NULL CHECK (tipo IN ('Preventivo','Correctivo')),
  descripcion TEXT NOT NULL CHECK (length(trim(descripcion)) > 0),
  observaciones TEXT,
  tecnico TEXT,
  UNIQUE (id, equipo_id)   -- destino de la clave foránea compuesta de movimientos
);

-- ---------- MOVIMIENTOS ----------
CREATE TABLE IF NOT EXISTS movimientos (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  producto_id INTEGER NOT NULL REFERENCES productos(id) ON DELETE RESTRICT,
  tipo TEXT NOT NULL CHECK (tipo IN ('Entrada','Salida')),
  es_devolucion INTEGER NOT NULL DEFAULT 0 CHECK (es_devolucion IN (0,1)),
  cantidad_milesimas INTEGER NOT NULL CHECK (cantidad_milesimas > 0),
  fecha TEXT NOT NULL CHECK (date(fecha) IS fecha),
  motivo TEXT NOT NULL CHECK (length(trim(motivo)) > 0),
  equipo_id INTEGER REFERENCES equipos(id) ON DELETE RESTRICT,
  mantenimiento_id INTEGER,
  CHECK (mantenimiento_id IS NULL OR equipo_id IS NOT NULL),
  CHECK (es_devolucion = 0 OR (tipo = 'Entrada' AND equipo_id IS NOT NULL)),
  FOREIGN KEY (mantenimiento_id, equipo_id)
    REFERENCES mantenimientos (id, equipo_id) ON DELETE RESTRICT
);

-- ================= TRIGGERS DE PRODUCTOS =================
CREATE TRIGGER IF NOT EXISTS productos_alta_sin_existencia
BEFORE INSERT ON productos
WHEN NEW.cantidad_milesimas <> 0
BEGIN SELECT RAISE(ABORT, 'La existencia inicial se registra como un movimiento de Entrada'); END;

CREATE TRIGGER IF NOT EXISTS productos_cantidad_solo_por_movimientos
BEFORE UPDATE OF cantidad_milesimas ON productos
WHEN NEW.cantidad_milesimas <>
  (SELECT COALESCE(SUM(CASE tipo WHEN 'Entrada' THEN cantidad_milesimas
                                 ELSE -cantidad_milesimas END), 0)
     FROM movimientos WHERE producto_id = OLD.id)
BEGIN SELECT RAISE(ABORT, 'La cantidad solo puede cambiar mediante movimientos'); END;

CREATE TRIGGER IF NOT EXISTS productos_unidad_bloqueada
BEFORE UPDATE OF unidad ON productos
WHEN NEW.unidad <> OLD.unidad
 AND EXISTS (SELECT 1 FROM movimientos WHERE producto_id = OLD.id)
BEGIN SELECT RAISE(ABORT, 'No se puede cambiar la unidad: el producto tiene movimientos'); END;

-- ================= TRIGGERS DE MOVIMIENTOS =================
CREATE TRIGGER IF NOT EXISTS mov_valida_entero
BEFORE INSERT ON movimientos
WHEN NEW.cantidad_milesimas % 1000 <> 0
 AND (SELECT unidad FROM productos WHERE id = NEW.producto_id) IN ('Pieza','Rollo','Paquete')
BEGIN SELECT RAISE(ABORT, 'Esta unidad solo admite cantidades enteras'); END;

CREATE TRIGGER IF NOT EXISTS mov_valida_existencias
BEFORE INSERT ON movimientos
WHEN NEW.tipo = 'Salida'
 AND NEW.cantidad_milesimas >
     (SELECT cantidad_milesimas FROM productos WHERE id = NEW.producto_id)
BEGIN SELECT RAISE(ABORT, 'Existencias insuficientes'); END;

-- Una devolución no puede superar lo retirado (neto) del mismo producto para ese equipo
CREATE TRIGGER IF NOT EXISTS mov_valida_devolucion_equipo
BEFORE INSERT ON movimientos
WHEN NEW.es_devolucion = 1 AND NEW.equipo_id IS NOT NULL
 AND NEW.cantidad_milesimas >
   (SELECT COALESCE(SUM(CASE WHEN tipo = 'Salida' THEN cantidad_milesimas
                             WHEN es_devolucion = 1 THEN -cantidad_milesimas
                             ELSE 0 END), 0)
      FROM movimientos
     WHERE producto_id = NEW.producto_id AND equipo_id = NEW.equipo_id)
BEGIN SELECT RAISE(ABORT, 'La devolución supera lo retirado de este producto para este equipo'); END;

-- ... y, si está vinculada a un mantenimiento, tampoco puede superar lo retirado en ese mantenimiento
CREATE TRIGGER IF NOT EXISTS mov_valida_devolucion_mantenimiento
BEFORE INSERT ON movimientos
WHEN NEW.es_devolucion = 1 AND NEW.mantenimiento_id IS NOT NULL
 AND NEW.cantidad_milesimas >
   (SELECT COALESCE(SUM(CASE WHEN tipo = 'Salida' THEN cantidad_milesimas
                             WHEN es_devolucion = 1 THEN -cantidad_milesimas
                             ELSE 0 END), 0)
      FROM movimientos
     WHERE producto_id = NEW.producto_id AND mantenimiento_id = NEW.mantenimiento_id)
BEGIN SELECT RAISE(ABORT, 'La devolución supera lo retirado de este producto en ese mantenimiento'); END;

CREATE TRIGGER IF NOT EXISTS mov_actualiza_existencias
AFTER INSERT ON movimientos
BEGIN
  UPDATE productos
     SET cantidad_milesimas = cantidad_milesimas
         + CASE NEW.tipo WHEN 'Entrada' THEN NEW.cantidad_milesimas
                         ELSE -NEW.cantidad_milesimas END
   WHERE id = NEW.producto_id;
END;

-- ================= FECHAS FUTURAS =================
CREATE TRIGGER IF NOT EXISTS mov_fecha_no_futura
BEFORE INSERT ON movimientos
WHEN date(NEW.fecha) IS NEW.fecha AND NEW.fecha > date('now','localtime')
BEGIN SELECT RAISE(ABORT, 'La fecha no puede ser futura'); END;

CREATE TRIGGER IF NOT EXISTS mant_fecha_no_futura_ins
BEFORE INSERT ON mantenimientos
WHEN date(NEW.fecha) IS NEW.fecha AND NEW.fecha > date('now','localtime')
BEGIN SELECT RAISE(ABORT, 'La fecha no puede ser futura'); END;

CREATE TRIGGER IF NOT EXISTS mant_fecha_no_futura_upd
BEFORE UPDATE OF fecha ON mantenimientos
WHEN date(NEW.fecha) IS NEW.fecha AND NEW.fecha > date('now','localtime')
BEGIN SELECT RAISE(ABORT, 'La fecha no puede ser futura'); END;

-- ================= HISTORIAL INMUTABLE =================
CREATE TRIGGER IF NOT EXISTS movimientos_no_update
BEFORE UPDATE ON movimientos
BEGIN SELECT RAISE(ABORT, 'Los movimientos no se pueden modificar'); END;

CREATE TRIGGER IF NOT EXISTS movimientos_no_delete
BEFORE DELETE ON movimientos
BEGIN SELECT RAISE(ABORT, 'Los movimientos no se pueden eliminar'); END;

-- ================= ÍNDICES =================
CREATE INDEX IF NOT EXISTS idx_mant_equipo  ON mantenimientos(equipo_id, fecha);
CREATE INDEX IF NOT EXISTS idx_mov_producto ON movimientos(producto_id, fecha);
CREATE INDEX IF NOT EXISTS idx_mov_equipo   ON movimientos(equipo_id);
CREATE INDEX IF NOT EXISTS idx_mov_mant     ON movimientos(mantenimiento_id);

