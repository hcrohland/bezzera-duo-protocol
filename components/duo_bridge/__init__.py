"""ESPHome external component: Bezzera Duo bus bridge.

One instance owns both UART hubs of the halved CN6 line (display side +
mainboard side) and relays, sniffs, and injects frames (mode 0
pass-through + Override). Status of spec #11: scaffold (#12), pure protocol
core (#13), the bus-owning runtime — relay/sniff loop, Override injection,
own-request filtering (#14) — observable sniffed frames via ``frame_log``
(#16) — and the native entities (#15): the Arduino MQTT layer's
machine-state entities as sensor/text_sensor/binary_sensor/switch/button,
polling the machine state decoded from the sniffed frames.

ESPHome floor: 2026.12.0 (needs ``PayloadLengthU16BE`` and
``uart.claim_exclusive``; see docs/research/esphome-baseline.md on branch
``research/esphome-baseline``). ESPHome has no component-side version
manifest, so the floor is enforced by ``esphome: min_version:`` in the
reference YAMLs (atom-s3-lite.yaml here) and declared at this baseline.
Distribution: consumed via ``github://hcrohland/bezzera-duo-protocol@<tag>``
with ``refresh: never`` — pin both the component ref and the ESPHome version.
"""

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import (
    binary_sensor,
    button,
    number,
    sensor,
    switch,
    text_sensor,
    uart,
)
from esphome.const import (
    CONF_ID,
    CONF_NAME,
    CONF_UPDATE_INTERVAL,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_PRESSURE,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    DEVICE_CLASS_TEMPERATURE,
    ICON_COUNTER,
    ICON_POWER,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_CELSIUS,
    UNIT_SECOND,
)
from esphome.types import ConfigType

DOMAIN = "duo_bridge"
DEPENDENCIES = ["uart", "sensor", "binary_sensor", "text_sensor", "switch", "button", "number"]
CODEOWNERS = ["@hcrohland"]

duo_bridge_ns = cg.esphome_ns.namespace("duo_bridge")
DuoBridge = duo_bridge_ns.class_("DuoBridge", cg.Component)
DuoValue = duo_bridge_ns.enum("DuoValue")
DuoValueSensor = duo_bridge_ns.class_("DuoValueSensor", sensor.Sensor, cg.PollingComponent)
DuoValueTextSensor = duo_bridge_ns.class_("DuoValueTextSensor", text_sensor.TextSensor, cg.PollingComponent)
DuoValueBinarySensor = duo_bridge_ns.class_(
    "DuoValueBinarySensor", binary_sensor.BinarySensor, cg.PollingComponent
)
DuoMachineSwitch = duo_bridge_ns.class_("DuoMachineSwitch", switch.Switch, cg.PollingComponent)
DuoKeypressButton = duo_bridge_ns.class_("DuoKeypressButton", button.Button)
DuoClockNumber = duo_bridge_ns.class_("DuoClockNumber", number.Number)
DuoClockButton = duo_bridge_ns.class_("DuoClockButton", button.Button)

CONF_DISPLAY_UART_ID = "display_uart_id"
CONF_MAINBOARD_UART_ID = "mainboard_uart_id"
CONF_FRAME_LOG = "frame_log"
CONF_STATUS_POLL_INTERVAL = "status_poll_interval"
CONF_KEYPRESSES = "keypresses"
# Entity name overrides — every entity exists out of the box with its
# German default name (parity with the Arduino HA discovery), the keys only
# rename.
CONF_KAFFEE = "kaffee_temp"
CONF_SERVICE = "service_temp"
CONF_DRUCK_PUMPE = "druck_pumpe"
CONF_DRUCK_KESSEL = "druck_kessel"
CONF_ZUSTAND = "zustand"
CONF_ALARM = "alarm"
CONF_ALARM_TEXT = "alarm_text"
CONF_MASCHINE = "maschine"
CONF_BEREIT = "bereit"
CONF_BEZUG = "bezug_laeuft"
CONF_BEZUEGE = "bezuege"
CONF_LETZTER_BEZUG = "letzter_bezug"

DUO_VALUE = {
    "kaffee": DuoValue.DUO_VALUE_KAFFEE,
    "service": DuoValue.DUO_VALUE_SERVICE,
    "druck_pumpe": DuoValue.DUO_VALUE_DRUCK_PUMPE,
    "druck_kessel": DuoValue.DUO_VALUE_DRUCK_KESSEL,
    "status": DuoValue.DUO_VALUE_STATUS,
    "alarm_text": DuoValue.DUO_VALUE_ALARM_TEXT,
    "alarm": DuoValue.DUO_VALUE_ALARM,
    "bereit": DuoValue.DUO_VALUE_BEREIT,
    "bezug": DuoValue.DUO_VALUE_BEZUG,
    "maschine_an": DuoValue.DUO_VALUE_MASCHINE_AN,
    "bezuege": DuoValue.DUO_VALUE_BEZUEGE,
    "letzter_dauer": DuoValue.DUO_VALUE_LETZTE_DAUER,
}


def _entity_schema(cls, default_name, *, poll=True):
    """One built-in entity: created always, ``name`` renames it."""
    schema = {
        cv.GenerateID(): cv.declare_id(cls),
        cv.Optional(CONF_NAME, default=default_name): cv.string,
    }
    if poll:
        schema[cv.Optional(CONF_UPDATE_INTERVAL, default="5s")] = cv.update_interval
    return cv.Schema(schema)


# Tastencode buttons (parity: the touch configuration writes the code to
# VP 0x0000; ``page`` is the follow page from docs/tasten.json, optional).
KEYPRESS_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(DuoKeypressButton),
        cv.Required(CONF_NAME): cv.string,
        cv.Required("code"): cv.int_range(0, 65535),
        cv.Optional("page"): cv.int_range(0, 299),
    }
)

CLOCK_NUMBER_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(DuoClockNumber),
        cv.Optional(CONF_NAME): cv.string,
    }
)
CLOCK_BUTTON_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(DuoClockButton),
        cv.Optional(CONF_NAME, default="Uhr stellen"): cv.string,
    }
)
CLOCK_SCHEMA = cv.Schema(
    {
        cv.Optional("stunde", default={}): CLOCK_NUMBER_SCHEMA,
        cv.Optional("minute", default={}): CLOCK_NUMBER_SCHEMA,
        cv.Optional("tag", default={}): CLOCK_NUMBER_SCHEMA,
        cv.Optional("monat", default={}): CLOCK_NUMBER_SCHEMA,
        cv.Optional("jahr", default={}): CLOCK_NUMBER_SCHEMA,
        cv.Optional("button", default={}): CLOCK_BUTTON_SCHEMA,
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        # API gotcha from the probe: the component id needs cv.GenerateID().
        cv.GenerateID(): cv.declare_id(DuoBridge),
        cv.Required(CONF_DISPLAY_UART_ID): cv.use_id(uart.UARTComponent),
        cv.Required(CONF_MAINBOARD_UART_ID): cv.use_id(uart.UARTComponent),
        # Log every decoded sniffed frame (direction, VP/cmd, payload hex) at
        # debug log level — line debugging like the Arduino bridge's USB
        # protocol output (issue #16). Off by default; while off no frame
        # observer is attached, so the relay path costs nothing.
        cv.Optional(CONF_FRAME_LOG, default=False): cv.boolean,
        # Status poll (seconds): the bridge reads VP 0x0050 itself so the
        # machine state stays fresh; the reply is consumed by the
        # own-request filter and decoded by the frame observer.
        cv.Optional(CONF_STATUS_POLL_INTERVAL, default=5): cv.positive_int,
        # Machine-state entities (issue #15), each renamable, all created
        # out of the box with German default names and device classes.
        cv.Optional(CONF_KAFFEE, default={}): _entity_schema(
            DuoValueSensor, "Kaffeekessel"
        ),
        cv.Optional(CONF_SERVICE, default={}): _entity_schema(
            DuoValueSensor, "Servicekessel"
        ),
        cv.Optional(CONF_DRUCK_PUMPE, default={}): _entity_schema(
            DuoValueSensor, "Pumpendruck"
        ),
        cv.Optional(CONF_DRUCK_KESSEL, default={}): _entity_schema(
            DuoValueSensor, "Druck Servicekessel"
        ),
        cv.Optional(CONF_BEZUEGE, default={}): _entity_schema(
            DuoValueSensor, "Bezüge Maschine"
        ),
        cv.Optional(CONF_LETZTER_BEZUG, default={}): _entity_schema(
            DuoValueSensor, "Letzter Bezug"
        ),
        cv.Optional(CONF_ZUSTAND, default={}): _entity_schema(
            DuoValueTextSensor, "Zustand"
        ),
        cv.Optional(CONF_ALARM_TEXT, default={}): _entity_schema(
            DuoValueTextSensor, "Alarmtext"
        ),
        cv.Optional(CONF_ALARM, default={}): _entity_schema(
            DuoValueBinarySensor, "Alarm"
        ),
        cv.Optional(CONF_BEREIT, default={}): _entity_schema(
            DuoValueBinarySensor, "Bereit"
        ),
        cv.Optional(CONF_BEZUG, default={}): _entity_schema(
            DuoValueBinarySensor, "Bezug läuft"
        ),
        cv.Optional(CONF_MASCHINE, default={}): _entity_schema(
            DuoMachineSwitch, "Maschine", poll=False
        ),
        # Tastencode injection buttons from the touch configuration
        # (docs/tasten.json): name, code (written to VP 0x0000), optional
        # follow page. Empty by default — the on/off switch covers the
        # start/standby codes.
        cv.Optional(CONF_KEYPRESSES, default=[]): cv.ensure_list(KEYPRESS_SCHEMA),
        # Clock settable from HA: five numbers + "Uhr stellen" button run
        # the display's "Datum und Uhrzeit" sequence (code 23 -> page x57 ->
        # VP 0x002E -> OK).
        cv.Optional("clock", default={}): CLOCK_SCHEMA,
    }
)


def _final_validate(config: ConfigType) -> ConfigType:
    # One instance owns both hubs: no second reader or writer on either UART
    # (a split reader would drop bytes from the relay path).
    uart.claim_exclusive(config, DOMAIN, conf_key=CONF_DISPLAY_UART_ID)
    uart.claim_exclusive(config, DOMAIN, conf_key=CONF_MAINBOARD_UART_ID)
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(
        var.set_display_uart(await cg.get_variable(config[CONF_DISPLAY_UART_ID]))
    )
    cg.add(
        var.set_mainboard_uart(
            await cg.get_variable(config[CONF_MAINBOARD_UART_ID])
        )
    )
    if config[CONF_FRAME_LOG]:
        # Config-gated (issue #16): attach the debug-logging frame observer
        # through the existing sniffing hook. Off by default — no observer,
        # nothing extra on the relay path.
        cg.add(
            var.set_frame_observer(
                cg.RawExpression("esphome::duo_bridge::make_frame_log_observer()")
            )
        )
    cg.add(var.set_status_poll_interval(config[CONF_STATUS_POLL_INTERVAL] * 1000))

    async def _sensor(key, duo_value, **kw):
        conf = dict(config[key])
        conf.update(kw)
        return await sensor.new_sensor(conf, var, duo_value)

    async def _text(key, duo_value, **kw):
        conf = dict(config[key])
        conf.update(kw)
        return await text_sensor.new_text_sensor(conf, var, duo_value)

    async def _binary(key, duo_value, **kw):
        conf = dict(config[key])
        conf.update(kw)
        return await binary_sensor.new_binary_sensor(conf, var, duo_value)

    await _sensor(
        CONF_KAFFEE,
        DUO_VALUE["kaffee"],
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=0,
    )
    await _sensor(
        CONF_SERVICE,
        DUO_VALUE["service"],
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=0,
    )
    await _sensor(
        CONF_DRUCK_PUMPE,
        DUO_VALUE["druck_pumpe"],
        device_class=DEVICE_CLASS_PRESSURE,
        state_class=STATE_CLASS_MEASUREMENT,
        unit_of_measurement="bar",
        icon="hass:gauge",
    )
    await _sensor(
        CONF_DRUCK_KESSEL,
        DUO_VALUE["druck_kessel"],
        device_class=DEVICE_CLASS_PRESSURE,
        state_class=STATE_CLASS_MEASUREMENT,
        unit_of_measurement="bar",
        icon="hass:gauge",
    )
    await _sensor(
        CONF_BEZUEGE,
        DUO_VALUE["bezuege"],
        state_class=STATE_CLASS_TOTAL_INCREASING,
        icon=ICON_COUNTER,
    )
    await _sensor(
        CONF_LETZTER_BEZUG,
        DUO_VALUE["letzter_dauer"],
        device_class=DEVICE_CLASS_DURATION,
        state_class=STATE_CLASS_MEASUREMENT,
        unit_of_measurement=UNIT_SECOND,
    )
    await _text(CONF_ZUSTAND, DUO_VALUE["status"], icon="mdi:coffee-maker")
    await _text(CONF_ALARM_TEXT, DUO_VALUE["alarm_text"], icon="mdi:alert-circle-outline")
    await _binary(CONF_ALARM, DUO_VALUE["alarm"], device_class=DEVICE_CLASS_PROBLEM)
    await _binary(CONF_BEREIT, DUO_VALUE["bereit"], icon="mdi:coffee")
    await _binary(
        CONF_BEZUG, DUO_VALUE["bezug"], device_class=DEVICE_CLASS_RUNNING
    )
    await switch.new_switch(
        dict(config[CONF_MASCHINE], icon=ICON_POWER), var
    )

    for kp in config[CONF_KEYPRESSES]:
        await button.new_button(
            kp, var, kp["code"], kp.get("page", -1)
        )

    # Clock: five plain numbers + the set button.
    ranges = {
        "stunde": ("Uhr: Stunde", 0, 23),
        "minute": ("Uhr: Minute", 0, 59),
        "tag": ("Uhr: Tag", 1, 31),
        "monat": ("Uhr: Monat", 1, 12),
        "jahr": ("Uhr: Jahr", 0, 99),
    }
    nums = {}
    for key, (default_name, lo, hi) in ranges.items():
        conf = dict(config["clock"][key])
        conf.setdefault(CONF_NAME, default_name)
        nums[key] = await number.new_number(
            conf, min_value=lo, max_value=hi, step=1
        )
    clock_btn = await button.new_button(config["clock"]["button"], var)
    cg.add(clock_btn.set_bridge(var))
    for key in ("stunde", "minute", "tag", "monat", "jahr"):
        cg.add(getattr(clock_btn, f"set_{key}")(nums[key]))