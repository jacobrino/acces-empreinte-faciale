package com.example.iotcontrolapp;

import androidx.appcompat.app.AppCompatActivity;
import android.os.Bundle;

// La classe doit exister et étendre AppCompatActivity.
public class ResetPasswordActivity extends AppCompatActivity {

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // Assurez-vous d'avoir un fichier XML de layout correspondant : activity_reset_password.xml
        setContentView(R.layout.activity_reset_password);
    }
}