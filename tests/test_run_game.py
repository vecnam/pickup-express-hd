import pytest

from tools.dev.run_game import parse_keys, parse_script


def test_parse_keys_repeats_and_normalizes():
    assert parse_keys("enter, down*3") == ["ENTER", "DOWN", "DOWN", "DOWN"]


def test_parse_keys_rejects_unknown():
    with pytest.raises(ValueError):
        parse_keys("ENTER,CTRL")


def test_parse_script():
    steps = parse_script("wait 8; shot menu; keys ENTER,DOWN*2; wait 0.5")
    assert steps == [("wait", 8.0), ("shot", "menu"), ("keys", ["ENTER", "DOWN", "DOWN"]), ("wait", 0.5)]


@pytest.mark.parametrize("bad", ["jump 3", "shot ../x", "shot", "wait x"])
def test_parse_script_rejects_bad_steps(bad):
    with pytest.raises(ValueError):
        parse_script(bad)
