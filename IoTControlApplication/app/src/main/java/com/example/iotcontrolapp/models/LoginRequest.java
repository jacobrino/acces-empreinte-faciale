package com.example.iotcontrolapp.models;

import com.google.gson.annotations.SerializedName;

public class LoginRequest {
    @SerializedName("auth_id")
    private String authId;

    public LoginRequest(String authId) {
        this.authId = authId;
    }
}