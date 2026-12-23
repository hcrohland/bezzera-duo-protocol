"""ESPHome external component: Bezzera Duo bus bridge.

One instance owns both UART hubs of the halved CN6 line (display side +
mainboard side) and relays, sniffs, and injects frames (mode 0
pass-through + Override). Status of spec #11: scaffold (#12), pure protocol
core (#13), the bus-owning runtime — relay/sniff loop, Override injection,
own-request filtering (#14) — observable sniffed frames via ``frame_log``
(#16) — and the native entities (#15): the Arduino MQTT layer's
machine-state entities as sensor/text_sensor/binary_sensor/switch/button,
polling the machine state decoded from the sniffed frames, plus the
``on_shot_done``/``on_ready`` event triggers (spec US22).

ESPHome floor: 2026.12.0 (needs ``PayloadLengthU16BE`` and
``uart.claim_exclusive``; see docs/research/esphome-baseline.md on branch
``research/esphome-baseline``). ESPHome has no component-side version
manifest, so the floor is enforced by ``esphome: min_version:`` in the
reference YAMLs (atom-s3-lite.yaml here) and declared at this baseline.
Distribution: consumed via ``github://hcrohland/bezzera-duo-protocol@<tag>``
with ``refresh: never`` — pin both the component ref and the ESPHome version.
User-facing documentation: ``README.md`` next to this file. Every YAML option
in the schemas carries a doc string (voluptuous ``Marker.description``,
attached by ``_doc``) for schema-doc readers (issue #18, user story 16).
"""

import esphome.automation as automation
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
CONF_ON_SHOT_DONE = "on_shot_done"
CONF_ON_READY = "on_ready"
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

# One entry per polling value entity (review #9 — a new value is one entry
# here plus the C++ enum member and its publish case, no parallel map to keep
# in sync): conf key, DuoValue suffix (DUO_VALUE_<upper>), default name,
# entity kind, schema doc, entity kwargs. state_class kwargs are the
# sensor.StateClasses enum objects, not the esphome.const strings: the
# kwargs are merged into the (already validated) config in to_code, bypassing
# validate_state_class, and codegen emits the value verbatim into
# set_state_class(StateClass) — a raw string would not compile.
_VALUE_ENTITIES = (
    (CONF_KAFFEE, "kaffee", "Kaffeekessel", "sensor",
     "Kaffee boiler temperature in °C (sensor, device class temperature).",
     {"device_class": DEVICE_CLASS_TEMPERATURE,
      "state_class": sensor.StateClasses.STATE_CLASS_MEASUREMENT,
      "unit_of_measurement": UNIT_CELSIUS, "accuracy_decimals": 0}),
    (CONF_SERVICE, "service", "Servicekessel", "sensor",
     "Service boiler temperature in °C (sensor, device class temperature).",
     {"device_class": DEVICE_CLASS_TEMPERATURE,
      "state_class": sensor.StateClasses.STATE_CLASS_MEASUREMENT,
      "unit_of_measurement": UNIT_CELSIUS, "accuracy_decimals": 0}),
    (CONF_DRUCK_PUMPE, "druck_pumpe", "Pumpendruck", "sensor",
     "Pump pressure in bar (sensor, device class pressure).",
     {"device_class": DEVICE_CLASS_PRESSURE,
      "state_class": sensor.StateClasses.STATE_CLASS_MEASUREMENT,
      "unit_of_measurement": "bar", "icon": "hass:gauge"}),
    (CONF_DRUCK_KESSEL, "druck_kessel", "Druck Servicekessel", "sensor",
     "Service boiler pressure in bar (sensor, device class pressure).",
     {"device_class": DEVICE_CLASS_PRESSURE,
      "state_class": sensor.StateClasses.STATE_CLASS_MEASUREMENT,
      "unit_of_measurement": "bar", "icon": "hass:gauge"}),
    (CONF_BEZUEGE, "bezuege", "Bezüge Maschine", "sensor",
     "Total shots drawn by the machine (total-increasing sensor).",
     {"state_class": sensor.StateClasses.STATE_CLASS_TOTAL_INCREASING,
      "icon": ICON_COUNTER}),
    (CONF_LETZTER_BEZUG, "letzter_dauer", "Letzter Bezug", "sensor",
     "Duration of the last shot in seconds (sensor, device class duration).",
     {"device_class": DEVICE_CLASS_DURATION,
      "state_class": sensor.StateClasses.STATE_CLASS_MEASUREMENT,
      "unit_of_measurement": UNIT_SECOND}),
    (CONF_ZUSTAND, "status", "Zustand", "text",
     "Machine state as text from the VP 0x0050 status block (text sensor).",
     {"icon": "mdi:coffee-maker"}),
    (CONF_ALARM_TEXT, "alarm_text", "Alarmtext", "text",
     "Machine alarm message as text, e.g. 'Bitte Tank füllen' (text sensor).",
     {"icon": "mdi:alert-circle-outline"}),
    (CONF_ALARM, "alarm", "Alarm", "binary",
     "Alarm active (binary sensor, device class problem).",
     {"device_class": DEVICE_CLASS_PROBLEM}),
    (CONF_BEREIT, "bereit", "Bereit", "binary",
     "Machine ready — brew temperature reached (binary sensor).",
     {"icon": "mdi:coffee"}),
    (CONF_BEZUG, "bezug", "Bezug läuft", "binary",
     "A shot is being drawn right now (binary sensor, device class running).",
     {"device_class": DEVICE_CLASS_RUNNING}),
)

# Kind -> (C++ class, new_* factory, platform schema builder). The conf keys
# above match the CONF_* constants; the table is the single source for schema
# and codegen.
_VALUE_ENTITY_CLASSES = {
    "sensor": (DuoValueSensor, sensor.new_sensor, sensor.sensor_schema),
    "text": (DuoValueTextSensor, text_sensor.new_text_sensor, text_sensor.text_sensor_schema),
    "binary": (DuoValueBinarySensor, binary_sensor.new_binary_sensor, binary_sensor.binary_sensor_schema),
}


def _value_entity_schema_entries():
    """(marker, validator) pairs for the value entities, from _VALUE_ENTITIES."""
    for conf_key, _value, default_name, kind, doc, _kw in _VALUE_ENTITIES:
        cls, _factory, builder = _VALUE_ENTITY_CLASSES[kind]
        yield (
            _doc(cv.Optional(conf_key, default={}), doc),
            _entity_schema(cls, default_name, builder=builder),
        )


def _duo_value(value: str):
    """The DuoValue enum member for a value key (single mapping, by convention)."""
    return getattr(DuoValue, f"DUO_VALUE_{value.upper()}")

# Events (spec US22, parity with the Arduino ereignis topic): the component
# fires them on state transitions; the automations wire HA-side actions
# (notify, homeassistant.event, ...).
_CALLBACK_AUTOMATIONS = (
    automation.CallbackAutomation(CONF_ON_SHOT_DONE, "add_on_shot_done_callback"),
    automation.CallbackAutomation(CONF_ON_READY, "add_on_ready_callback"),
)


def _doc(marker, text):
    """Attach a doc string to a schema option marker and return it.

    voluptuous reserves ``Marker.description`` for exactly this ("an optional
    field, unused by Voluptuous itself"); ESPHome's ``cv.Optional`` and
    ``cv.Required`` do not forward it, so it is set after construction. Purely
    metadata for schema-doc readers — validation behaviour is unchanged.
    """
    marker.description = text
    return marker


def _entity_markers(cls, *, builder, name_marker, poll=False):
    """Marker dict for one built-in entity, composed on the platform's schema
    builder (``sensor.sensor_schema``, ``button.button_schema``, ...).

    The base is the platform schema, not a hand-rolled dict: the ``new_*``
    codegen factories do not re-validate, so a config missing entity-base keys
    (``disabled_by_default``, ``internal``, ...) crashes codegen in
    ``_setup_entity_impl`` with ``KeyError: 'disabled_by_default'``. The id
    and name markers come from the caller (the builder's copies are dropped),
    the entity's C++ class from ``cls``.
    """
    markers = {
        k: v
        for k, v in builder(cls).schema.items()
        if k.schema not in (CONF_ID, CONF_NAME)
    }
    markers[
        _doc(
            cv.GenerateID(),
            "Entity id; set only when other automations reference this entity.",
        )
    ] = cv.declare_id(cls)
    markers[name_marker] = cv.string
    if poll:
        markers[
            _doc(
                cv.Optional(CONF_UPDATE_INTERVAL, default="5s"),
                "How often the entity re-reads the machine state; default 5 s.",
            )
        ] = cv.update_interval
    return markers


def _entity_schema(cls, default_name, *, builder, poll=True):
    """One built-in entity: created always, ``name`` renames it."""
    return cv.Schema(
        _entity_markers(
            cls,
            builder=builder,
            name_marker=_doc(
                cv.Optional(CONF_NAME, default=default_name),
                f"Renames the entity; the built-in default is '{default_name}'.",
            ),
            poll=poll,
        )
    )


# Tastencode buttons (parity: the touch configuration writes the code to
# VP 0x0000; ``page`` is the follow page from docs/tasten.json, optional).
KEYPRESS_SCHEMA = cv.Schema(
    {
        **_entity_markers(
            DuoKeypressButton,
            builder=button.button_schema,
            name_marker=_doc(
                cv.Required(CONF_NAME), "Button name shown in Home Assistant."
            ),
        ),
        _doc(
            cv.Required("code"),
            "Tastencode written to VP 0x0000 — the 'wert' of the touch entry "
            "in docs/tasten.json.",
        ): cv.int_range(0, 65535),
        _doc(
            cv.Optional("page"),
            "Follow page written after the code — the 'folgeseite' of the "
            "touch entry; omit to write the code only.",
        ): cv.int_range(0, 299),
    }
)

CLOCK_NUMBER_SCHEMA = cv.Schema(
    _entity_markers(
        DuoClockNumber,
        builder=number.number_schema,
        name_marker=_doc(
            cv.Optional(CONF_NAME),
            "Renames this clock number; the default is 'Uhr: <field>' "
            "(e.g. 'Uhr: Stunde').",
        ),
    )
)
CLOCK_BUTTON_SCHEMA = cv.Schema(
    _entity_markers(
        DuoClockButton,
        builder=button.button_schema,
        name_marker=_doc(
            cv.Optional(CONF_NAME, default="Uhr stellen"),
            "Name of the button that writes the clock values; default "
            "'Uhr stellen'.",
        ),
    )
)
CLOCK_SCHEMA = cv.Schema(
    {
        _doc(cv.Optional("stunde", default={}), "Hour (0–23) to set."): CLOCK_NUMBER_SCHEMA,
        _doc(cv.Optional("minute", default={}), "Minute (0–59) to set."): CLOCK_NUMBER_SCHEMA,
        _doc(cv.Optional("tag", default={}), "Day (1–31) to set."): CLOCK_NUMBER_SCHEMA,
        _doc(cv.Optional("monat", default={}), "Month (1–12) to set."): CLOCK_NUMBER_SCHEMA,
        _doc(cv.Optional("jahr", default={}), "Year (0–99, two digits) to set."): CLOCK_NUMBER_SCHEMA,
        _doc(
            cv.Optional("button", default={}),
            "The 'Uhr stellen' button that runs the clock-set sequence with "
            "the five numbers.",
        ): CLOCK_BUTTON_SCHEMA,
    }
)

CONFIG_SCHEMA = cv.Schema(
    {
        # API gotcha from the probe: the component id needs cv.GenerateID().
        _doc(
            cv.GenerateID(),
            "Component id; exactly one duo_bridge instance owns both UART hubs.",
        ): cv.declare_id(DuoBridge),
        _doc(
            cv.Required(CONF_DISPLAY_UART_ID),
            "Id of the uart: component on the display side of the halved CN6 "
            "line (display TXD in, mainboard RX out); claimed exclusively — "
            "this component is its only reader and writer.",
        ): cv.use_id(uart.UARTComponent),
        _doc(
            cv.Required(CONF_MAINBOARD_UART_ID),
            "Id of the uart: component on the mainboard side of the halved "
            "CN6 line (mainboard TX in, display RXD out); claimed exclusively "
            "— this component is its only reader and writer.",
        ): cv.use_id(uart.UARTComponent),
        _doc(
            cv.Optional(CONF_FRAME_LOG, default=False),
            "Log every decoded sniffed frame (direction, VP/cmd, payload hex) "
            "at debug log level — line debugging like the Arduino bridge's USB "
            "protocol output (issue #16). Off by default; while off no frame "
            "observer is attached, so the relay path costs nothing.",
        ): cv.boolean,
        _doc(
            cv.Optional(CONF_STATUS_POLL_INTERVAL, default=5),
            "Seconds between the bridge's own VP 0x0050 status polls that keep "
            "the machine state fresh; the replies are consumed by the "
            "own-request filter and decoded by the frame observer.",
        ): cv.positive_int,
        # Machine-state entities (issue #15), each renamable, all created
        # out of the box with German default names and device classes —
        # generated from _VALUE_ENTITIES (one source, review #9).
        **dict(_value_entity_schema_entries()),
        _doc(
            cv.Optional(CONF_MASCHINE, default={}),
            "Machine on/off switch; toggling injects the display's start/standby "
            "keypress codes (Tastencode 1/0 plus the Start-/Standby page).",
        ): _entity_schema(
            DuoMachineSwitch, "Maschine", builder=switch.switch_schema, poll=False
        ),
        _doc(
            cv.Optional(CONF_KEYPRESSES, default=[]),
            "Tastencode injection buttons from the touch configuration "
            "(docs/tasten.json): each writes code to VP 0x0000 and optionally "
            "follows with page. Empty by default — the maschine switch covers "
            "the start/standby codes.",
        ): cv.ensure_list(KEYPRESS_SCHEMA),
        _doc(
            cv.Optional("clock", default={}),
            "Clock settable from HA: five numbers (stunde, minute, tag, monat, "
            "jahr) plus the 'Uhr stellen' button run the display's 'Datum und "
            "Uhrzeit' sequence (code 23 -> page x57 -> VP 0x002E -> OK).",
        ): CLOCK_SCHEMA,
        _doc(
            cv.Optional(CONF_ON_SHOT_DONE),
            "Fired when a shot ends (parity: the Arduino ereignis value "
            "'bezug_fertig'). Wire HA-side actions — e.g. a notify service — "
            "here; the firmware only detects.",
        ): automation.validate_automation({}),
        _doc(
            cv.Optional(CONF_ON_READY),
            "Fired when the machine reaches brew temperature and holds it for "
            "60 s (parity: the 'bereit' state). Wire HA-side actions here.",
        ): automation.validate_automation({}),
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

    # Value entities: one loop over _VALUE_ENTITIES (schema and codegen
    # share the table, review #9/#12).
    for conf_key, value, _default_name, kind, _doc_text, entity_kwargs in _VALUE_ENTITIES:
        conf = dict(config[conf_key])
        conf.update(entity_kwargs)
        _cls, new_entity, _builder = _VALUE_ENTITY_CLASSES[kind]
        await new_entity(conf, var, _duo_value(value))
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

    # Events: on_shot_done / on_ready automations (spec US22).
    await automation.build_callback_automations(var, config, _CALLBACK_AUTOMATIONS)