#include "obd_telemetry.h"
#include "obd_transport_mock.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool float_near(float a, float b, float eps) {
    const float diff = a - b;
    return (diff >= -eps) && (diff <= eps);
}

static void test_fast_slow_scheduling(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_poller_t poller;
    obd_telemetry_snapshot_t snap;

    obd_mock_ecu_init(&ecu, &transport);

    obd_poller_config_t cfg = obd_poller_default_config();
    cfg.slow_poll_divider = 3U;
    assert(obd_poller_init(&poller, &transport, &cfg) == OBD_TELEM_OK);

    /* Cycle 0: polls both FAST and SLOW PIDs */
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.link_state == OBD_LINK_ONLINE);
    assert(snap.sample_seq == 1U);
    assert(float_near(snap.rpm, 3200.0f, 0.5f));
    assert(float_near(snap.coolant_c, 91.0f, 0.5f));
    assert(float_near(snap.boost_bar, 0.437f, 0.005f));
    assert(snap.alert_flags == OBD_ALERT_NONE);

    /* Mutate both fast (RPM) and slow (Coolant) values */
    ecu.rpm = 4500.0f;
    ecu.coolant_c = 102.0f;

    /* Cycle 1: FAST updates immediately, SLOW waits for divider */
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(float_near(snap.rpm, 4500.0f, 0.5f));
    assert(float_near(snap.coolant_c, 91.0f, 0.5f));

    /* Cycle 2: still FAST only */
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(float_near(snap.coolant_c, 91.0f, 0.5f));

    /* Cycle 3: SLOW polls again and picks up 102 C */
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(float_near(snap.coolant_c, 102.0f, 0.5f));
}

static void test_alerts_and_dtc_lifecycle(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_poller_t poller;
    obd_telemetry_snapshot_t snap;

    obd_mock_ecu_init(&ecu, &transport);

    obd_poller_config_t cfg = obd_poller_default_config();
    cfg.slow_poll_divider = 1U;
    assert(obd_poller_init(&poller, &transport, &cfg) == OBD_TELEM_OK);

    /* Trigger overheat + low battery voltage alerts */
    ecu.coolant_c = 108.0f;
    ecu.voltage_v = 12.1f;
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert((snap.alert_flags & OBD_ALERT_COOLANT_HIGH) != 0U);
    assert((snap.alert_flags & OBD_ALERT_VOLT_LOW) != 0U);
    assert((snap.alert_flags & OBD_ALERT_DTC_ACTIVE) == 0U);

    /* Read active + pending DTCs -> activates DTC & PENDING alert flags */
    assert(obd_poller_refresh_dtcs(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.dtc_count == 2U);
    assert(strcmp(snap.dtcs[0].code, "P0171") == 0);
    assert(strcmp(snap.dtcs[1].code, "P0300") == 0);
    assert(snap.pending_dtc_count == 1U);
    assert(strcmp(snap.pending_dtcs[0].code, "P0302") == 0);
    assert((snap.alert_flags & OBD_ALERT_DTC_ACTIVE) != 0U);
    assert((snap.alert_flags & OBD_ALERT_PENDING_DTC) != 0U);

    /* Clear DTCs -> removes both stored and pending DTC flags */
    bool cleared = false;
    assert(obd_poller_clear_dtcs(&poller, &cleared) == OBD_TELEM_OK);
    assert(cleared == true);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.dtc_count == 0U);
    assert(snap.pending_dtc_count == 0U);
    assert((snap.alert_flags & OBD_ALERT_DTC_ACTIVE) == 0U);
    assert((snap.alert_flags & OBD_ALERT_PENDING_DTC) == 0U);
    assert((snap.alert_flags & OBD_ALERT_COOLANT_HIGH) != 0U);

    /* Trigger live sensor anomalies: Fuel Trim (|STFT+LTFT| >= 15%) and High IAT (>= 65 C) */
    ecu.coolant_c = 90.0f;
    ecu.voltage_v = 14.1f;
    ecu.stft_pct = 12.0f;
    ecu.ltft_pct = 8.0f;
    ecu.intake_c = 70.0f;
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert((snap.alert_flags & OBD_ALERT_FUEL_TRIM_HIGH) != 0U);
    assert((snap.alert_flags & OBD_ALERT_IAT_HIGH) != 0U);

    /* Return all sensors to normal -> all alerts clear */
    ecu.stft_pct = 1.0f;
    ecu.ltft_pct = -1.0f;
    ecu.intake_c = 32.0f;
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.alert_flags == OBD_ALERT_NONE);
}

static void test_deep_sleep_state_machine(void) {
    obd_mock_ecu_t ecu;
    obd_transport_t transport;
    obd_poller_t poller;
    obd_telemetry_snapshot_t snap;

    obd_mock_ecu_init(&ecu, &transport);

    obd_poller_config_t cfg = obd_poller_default_config();
    cfg.sleep_fail_threshold = 3U;
    assert(obd_poller_init(&poller, &transport, &cfg) == OBD_TELEM_OK);

    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_should_sleep(&poller) == false);

    /* Ignition turned off: ECU stops replying */
    ecu.ecu_awake = false;
    assert(obd_poller_step(&poller) == OBD_TELEM_ERR_TRANSPORT);
    assert(obd_poller_should_sleep(&poller) == false); /* debounce 1/3 */

    assert(obd_poller_step(&poller) == OBD_TELEM_ERR_TRANSPORT);
    assert(obd_poller_should_sleep(&poller) == false); /* debounce 2/3 */

    assert(obd_poller_step(&poller) == OBD_TELEM_ERR_TRANSPORT);
    assert(obd_poller_should_sleep(&poller) == true);  /* debounce 3/3 -> sleep! */
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.link_state == OBD_LINK_ECU_ASLEEP);

    /* Ignition back on: recovers immediately */
    ecu.ecu_awake = true;
    assert(obd_poller_step(&poller) == OBD_TELEM_OK);
    assert(obd_poller_should_sleep(&poller) == false);
    assert(obd_poller_get_snapshot(&poller, &snap) == OBD_TELEM_OK);
    assert(snap.link_state == OBD_LINK_ONLINE);
}

static void test_null_guards(void) {
    obd_poller_t poller;
    obd_telemetry_snapshot_t snap;
    bool cleared = false;

    assert(obd_poller_init(NULL, NULL, NULL) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_step(NULL) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_refresh_dtcs(NULL) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_clear_dtcs(NULL, &cleared) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_get_snapshot(NULL, &snap) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_get_snapshot(&poller, NULL) == OBD_TELEM_ERR_NULL_ARG);
    assert(obd_poller_should_sleep(NULL) == false);
}

int main(void) {
    test_fast_slow_scheduling();
    test_alerts_and_dtc_lifecycle();
    test_deep_sleep_state_machine();
    test_null_guards();
    printf("[PASS] All obd_telemetry poller & alert tests passed!\n");
    return 0;
}