package com.example.iotcontrolapp.models;

import com.google.gson.annotations.SerializedName;

public class DoorStatusResponse {
    @SerializedName("current_state")
    private String currentState;

    // Getters et Setters (nécessaires pour Gson)
    public String getCurrentState() {
        return currentState;
    }

    public void setCurrentState(String currentState) {
        this.currentState = currentState;
    }
}