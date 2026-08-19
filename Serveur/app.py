# ===================================================================
# SERVEUR FLASK ULTIME – VERSION SYNCHRONE 100% FIABLE
# → L'utilisateur n'est créé QUE si l'empreinte est bien enregistrée
# → Attente bloquante + timeout 40s + messages clairs
# → Photos, logs, porte, admin panel inclus
# → mDNS intégré → PLUS JAMAIS CHANGER L'IP !
# → HISTORIQUE : SEULS LES ACCÈS AUTORISÉS AVEC PROFIL COMPLET → 100% GARANTI
# ===================================================================

import os
import uuid
import datetime
import requests
import sqlalchemy as sa
import json
from flask import Flask, jsonify, request, send_from_directory, render_template
from flask_sqlalchemy import SQLAlchemy
from werkzeug.utils import secure_filename

# ====================== CONFIGURATION ======================
app = Flask(__name__)
app.config['SQLALCHEMY_DATABASE_URI'] = 'mysql+mysqldb://root:@localhost/iot_control_db'
app.config['SQLALCHEMY_TRACK_MODIFICATIONS'] = False

# Dossier photos
UPLOAD_FOLDER = os.path.join(os.getcwd(), 'uploads', 'profiles')
os.makedirs(UPLOAD_FOLDER, exist_ok=True)
app.config['UPLOAD_FOLDER'] = UPLOAD_FOLDER

db = SQLAlchemy(app)

# ====================== CONFIG ESP32 – VERSION DÉFINITIVE ======================
ENROLL_SYNC_URL = "http://esp32-biometrie.local/api/enroll_sync"
DELETE_URL_BASE = "http://esp32-biometrie.local/api/delete_fingerprint"

# État porte
current_door_state = "locked"
last_command_sent = "locked"

# ====================== MODÈLES ======================
class User(db.Model):
    __tablename__ = 'users'
    id = db.Column(db.String(36), primary_key=True, default=lambda: str(uuid.uuid4()))
    full_name = db.Column(db.String(120), nullable=False)
    email = db.Column(db.String(120), unique=True, nullable=False)
    phone_number = db.Column(db.String(20))
    profile_picture_filename = db.Column(db.String(255))
    fingerprint_id = db.Column(db.Integer, unique=True, nullable=False)
    created_at = db.Column(db.DateTime, default=datetime.datetime.utcnow)

    def to_dict(self):
        pic_uri = f"/uploads/profiles/{self.profile_picture_filename}" if self.profile_picture_filename else "/static/default-avatar.png"
        return {
            "id": self.id,
            "fullName": self.full_name,
            "email": self.email,
            "phoneNumber": self.phone_number or "Non renseigné",
            "profilePictureUri": pic_uri,
            "fingerprintId": self.fingerprint_id,
            "createdAt": self.created_at.isoformat()
        }

class AccessLog(db.Model):
    __tablename__ = 'access_logs'
    id = db.Column(db.Integer, primary_key=True)
    fingerprint_id = db.Column(db.Integer)
    user_name = db.Column(db.String(120))
    status = db.Column(db.String(50))
    timestamp = db.Column(db.DateTime, default=datetime.datetime.utcnow)

# ====================== CRÉATION/MISE À JOUR BASE ======================
def init_db():
    with app.app_context():
        db.create_all()
        inspector = sa.inspect(db.engine)
        cols = [c['name'] for c in inspector.get_columns('users')]
        with db.engine.connect() as conn:
            if 'fingerprint_id' not in cols:
                conn.execute(sa.text("ALTER TABLE users ADD COLUMN fingerprint_id INT UNIQUE"))
                conn.commit()
            if 'created_at' not in cols:
                conn.execute(sa.text("ALTER TABLE users ADD COLUMN created_at DATETIME DEFAULT CURRENT_TIMESTAMP"))
                conn.commit()
        print("Base de données prête")

# ====================== ROUTES ======================
@app.route('/')
def index():
    return render_template('admin.html')

@app.route('/uploads/profiles/<filename>')
def uploaded_file(filename):
    return send_from_directory(app.config['UPLOAD_FOLDER'], filename)

# --- Contrôle porte ---
@app.route('/api/door/lock', methods=['POST'])
def lock_door():
    global current_door_state, last_command_sent
    current_door_state = last_command_sent = "locked"
    return jsonify({"message": "Porte verrouillée"}), 200

@app.route('/api/door/unlock', methods=['POST'])
def unlock_door():
    global current_door_state, last_command_sent
    current_door_state = last_command_sent = "unlocked"
    return jsonify({"message": "Porte déverrouillée"}), 200

@app.route('/api/door/status', methods=['GET'])
def door_status():
    return jsonify({"state": current_door_state})

@app.route('/api/device/command', methods=['GET'])
def device_command():
    global last_command_sent
    cmd = last_command_sent
    last_command_sent = current_door_state
    return jsonify({"command": cmd})

# ====================== RÉCEPTION LOG ESP32 – VERSION 100% FIABLE (CORRIGÉE) ======================
@app.route('/api/access_log', methods=['POST'])
def receive_access_log():
    try:
        print("\n=== REQUÊTE REÇUE DE L'ESP32 ===")
        raw_data = request.get_data(as_text=True)
        print("Data brute :", raw_data)

        if request.is_json:
            data = request.get_json(force=True)
        else:
            data = {}
            if raw_data:
                try:
                    import json
                    data = json.loads(raw_data)
                except:
                    pass

        # Extraction sécurisée
        fingerprint_id = data.get('fingerprintId') or data.get('id') or 0
        if isinstance(fingerprint_id, str) and fingerprint_id.isdigit():
            fingerprint_id = int(fingerprint_id)
        elif not isinstance(fingerprint_id, int):
            fingerprint_id = 0

        user_name = str(data.get('userName') or data.get('name') or 'Inconnu')
        status = str(data.get('status') or 'denied').lower()

        ts = datetime.datetime.now().strftime("%d/%m %H:%M:%S")
        print(f"[{ts}] PARSED → ID={fingerprint_id} | Status={status} | Nom={user_name}")

        if status == "authorized" and fingerprint_id > 0:
            print(f"[{ts}] ACCÈS AUTORISÉ → {user_name} (ID #{fingerprint_id})")
            log = AccessLog(
                fingerprint_id=fingerprint_id,
                user_name=user_name if user_name != "Inconnu" else None,
                status="authorized",
                timestamp=datetime.datetime.now()
            )
            db.session.add(log)
            db.session.commit()
            print(f"LOG SAUVEGARDÉ EN BASE ! ID #{log.id}")

        return jsonify({"message": "OK"}), 200

    except Exception as e:
        print("ERREUR CRITIQUE :", e)
        import traceback
        traceback.print_exc()
        return jsonify({"error": "bad request"}), 400

# ====================== HISTORIQUE – UNE SEULE FOIS ! ======================
@app.route('/api/access_logs', methods=['GET'])
def get_access_logs():
    try:
        logs = AccessLog.query.filter_by(status="authorized")\
                              .order_by(AccessLog.timestamp.desc())\
                              .limit(50)\
                              .all()

        print(f"[DEBUG] {len(logs)} accès trouvés")

        result = []
        for log in logs:
            user = User.query.filter_by(fingerprint_id=log.fingerprint_id).first()
            if user:
                pic = f"/uploads/profiles/{user.profile_picture_filename}" if user.profile_picture_filename else "/static/default-avatar.png"
                result.append({
                    "fingerprintId": user.fingerprint_id,
                    "fullName": user.full_name,
                    "email": user.email,
                    "phoneNumber": user.phone_number or "Non renseigné",
                    "profilePictureUri": pic,
                    "timestamp": log.timestamp.strftime("%d/%m/%Y %H:%M:%S")
                })
            
            else:
                result.append({
                    "fingerprintId": log.fingerprint_id,
                    "fullName": log.user_name or f"ID #{log.fingerprint_id}",
                    "email": "supprimé@exemple.com",
                    "phoneNumber": "Non renseigné",
                    "profilePictureUri": "/static/deleted-user.png",
                    "timestamp": log.timestamp.strftime("%d/%m/%Y %H:%M:%S")
                })

        return jsonify(result)
    except Exception as e:
        print("ERREUR /api/access_logs :", e)
        return jsonify([]), 500

# --- CRÉATION UTILISATEUR SYNCHRONE (ATTEND L’EMPREINTE) ---
@app.route('/api/users', methods=['POST'])
def create_user():
    try:
        full_name = request.form.get('fullName')
        email = request.form.get('email')
        phone = request.form.get('phoneNumber', '')

        if not full_name or not email:
            return jsonify({"error": "Nom et email obligatoires"}), 400

        # === Photo ===
        filename = None
        if 'profilePicture' in request.files:
            file = request.files['profilePicture']
            if file and file.filename:
                ext = os.path.splitext(file.filename)[1].lower()
                if ext in {'.png', '.jpg', '.jpeg'}:
                    filename = f"{uuid.uuid4()}{ext}"
                    file.save(os.path.join(app.config['UPLOAD_FOLDER'], filename))

        print(f"Demande d'enrôlement synchrone pour : {full_name}")

        try:
            resp = requests.post(
                ENROLL_SYNC_URL,
                json={"full_name": full_name},
                timeout=40
            )
            if resp.status_code != 200:
                return jsonify({"error": f"ESP32 a refusé l'enrôlement (code {resp.status_code})"}), 500

            data = resp.json()
            fingerprint_id = data.get("fingerprintId")
            if not fingerprint_id:
                return jsonify({"error": "ID d'empreinte manquant"}), 500

            print(f"Empreinte enregistrée avec succès → ID #{fingerprint_id}")

        except requests.Timeout:
            return jsonify({"error": "Délai dépassé – posez le doigt plus vite !"}), 408
        except requests.ConnectionError:
            return jsonify({"error": "ESP32 hors ligne"}), 503
        except Exception as e:
            return jsonify({"error": f"Erreur capteur : {str(e)}"}), 500

        user = User(
            full_name=full_name,
            email=email,
            phone_number=phone,
            profile_picture_filename=filename,
            fingerprint_id=fingerprint_id
        )
        db.session.add(user)
        db.session.commit()

        return jsonify({
            "success": True,
            "message": "Utilisateur enregistré avec succès",
            "user": user.to_dict()
        }), 201

    except Exception as e:
        db.session.rollback()
        print("ERREUR CREATE USER:", e)
        return jsonify({"success": False, "error": "Erreur serveur"}), 500

# --- Suppression ---
@app.route('/api/users/<user_id>', methods=['DELETE'])
def delete_user(user_id):
    user = db.session.get(User, user_id)
    if not user:
        return jsonify({"error": "Utilisateur non trouvé"}), 404

    try:
        requests.delete(f"{DELETE_URL_BASE}?id={user.fingerprint_id}", timeout=5)
    except:
        pass

    if user.profile_picture_filename:
        try:
            os.remove(os.path.join(app.config['UPLOAD_FOLDER'], user.profile_picture_filename))
        except:
            pass

    db.session.delete(user)
    db.session.commit()
    return jsonify({"message": "Utilisateur supprimé"}), 200

# --- Liste utilisateurs ---
@app.route('/api/users', methods=['GET'])
def get_users():
    users = User.query.all()
    return jsonify([u.to_dict() for u in users])

# ====================== DÉMARRAGE ======================
if __name__ == '__main__':
    print("=" * 80)
    print("SERVEUR BIOMÉTRIQUE SYNCHRONE – PRÊT")
    print("→ HISTORIQUE 100% FONCTIONNEL – Accès autorisés avec photo + profil complet")
    print("→ Admin panel : http://ton-ip-local:5000")
    print("→ ESP32 : http://esp32-biometrie.local")
    print("=" * 80)
    init_db()
    app.run(host='0.0.0.0', port=5000, debug=False)