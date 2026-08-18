package com.example.iotcontrolapp.models;

import com.google.gson.annotations.SerializedName;

// Utilisée pour les réponses simples du serveur (success/error pour CRUD/unlock)
public class MessageResponse {
    @SerializedName("message")
    private String message;

    // Peut être utile pour les réponses d'ajout d'utilisateur si le serveur renvoie l'objet créé
    @SerializedName("user")
    private User user;

    public String getMessage() {
        return message;
    }

    public User getUser() {
        return user;
    }
}