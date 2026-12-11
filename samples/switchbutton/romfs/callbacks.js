function OnSwitchChanged(caller) {
    const label = GetElementById(caller.name + "_state");
    label.text = caller.switchState ? "ON" : "OFF";
    label.textColor = caller.switchState ? 0xFF75A9FF : 0xFFB8C2CE;

    if (caller.name == "image_toggle") {
        caller.SetImage(caller.switchState ? "signal" : "wifi");
    }
}

function OnExit() {
    Exit();
}
