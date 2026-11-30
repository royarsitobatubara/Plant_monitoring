PYTHON = ./.venv/Scripts/python.exe

init:
	python -m venv .venv
	python -m pip install -r requirements.txt

upgrade:
	python -m pip freeze > requirements.txt

run:
	python -m streamlit run app.py