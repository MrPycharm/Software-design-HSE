#include <cmath>
#include <iostream>
#include <limits>  // Для очистки потока ввода
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// ==========================================
// 1. СЛОЙ ДОМЕНА (Domain Layer)
// ==========================================

struct Student
{
    std::string id;
    std::string name;
};

struct Criterion
{
    std::string id;
    std::string name;
    double max_score;
    double weight;
};

struct Evaluation
{
    std::string student_id;
    std::string criterion_id;
    double score;
};

struct FinalGrade
{
    std::string student_id;
    double total_score;
};

class IGradeCalculationStrategy
{
public:
    virtual ~IGradeCalculationStrategy() = default;
    virtual double calculate(
        const std::vector<Evaluation>& evals,
        const std::unordered_map<std::string, Criterion>& criteria) const = 0;
};

class WeightedGradeStrategy: public IGradeCalculationStrategy
{
public:
    double calculate(const std::vector<Evaluation>& evals,
                     const std::unordered_map<std::string, Criterion>& criteria)
        const override
    {
        double final_score = 0.0;
        for(const auto& ev: evals)
        {
            auto it = criteria.find(ev.criterion_id);
            if(it != criteria.end())
            {
                const auto& crit = it->second;
                double normalized = (ev.score / crit.max_score) * crit.weight;
                final_score += normalized;
            }
        }
        return std::round(final_score * 100.0) / 100.0;
    }
};

class EvaluationFactory
{
public:
    static Evaluation create(const std::string& student_id,
                             const Criterion& criterion, double score)
    {
        if(score < 0 || score > criterion.max_score)
        {
            throw std::invalid_argument(
                "Оценка " + std::to_string(score) +
                " выходит за рамки критерия '" + criterion.name +
                "' (макс: " + std::to_string(criterion.max_score) + ")");
        }
        return Evaluation{student_id, criterion.id, score};
    }
};

// ==========================================
// 2. СЛОЙ ПРИЛОЖЕНИЯ (Application Layer)
// ==========================================

class IStudentRepository
{
public:
    virtual ~IStudentRepository() = default;
    virtual void save(const Student& student) = 0;
    virtual std::optional<Student> get(const std::string& id) const = 0;
};

class IRubricRepository
{
public:
    virtual ~IRubricRepository() = default;
    virtual void save(const Criterion& criterion) = 0;
    virtual std::optional<Criterion> get(const std::string& id) const = 0;
    virtual std::unordered_map<std::string, Criterion> getAll() const = 0;
};

class IEvaluationRepository
{
public:
    virtual ~IEvaluationRepository() = default;
    virtual void save(const Evaluation& eval) = 0;
    virtual std::vector<Evaluation>
    getByStudent(const std::string& student_id) const = 0;
};

class POSApplication
{
private:
    std::shared_ptr<IStudentRepository> studentRepo;
    std::shared_ptr<IRubricRepository> rubricRepo;
    std::shared_ptr<IEvaluationRepository> evalRepo;
    std::shared_ptr<IGradeCalculationStrategy> strategy;

public:
    POSApplication(std::shared_ptr<IStudentRepository> sRepo,
                   std::shared_ptr<IRubricRepository> rRepo,
                   std::shared_ptr<IEvaluationRepository> eRepo,
                   std::shared_ptr<IGradeCalculationStrategy> strat)
        : studentRepo(sRepo), rubricRepo(rRepo), evalRepo(eRepo),
          strategy(strat)
    {
    }

    void addStudent(const std::string& id, const std::string& name)
    {
        studentRepo->save(Student{id, name});
    }

    void addCriterion(const std::string& id, const std::string& name,
                      double max_score, double weight)
    {
        rubricRepo->save(Criterion{id, name, max_score, weight});
    }

    void gradeStudent(const std::string& student_id,
                      const std::string& criterion_id, double score)
    {
        if(!studentRepo->get(student_id).has_value())
        {
            throw std::invalid_argument("Студент с ID '" + student_id +
                                        "' не найден.");
        }

        auto criterion = rubricRepo->get(criterion_id);
        if(!criterion.has_value())
        {
            throw std::invalid_argument("Критерий с ID '" + criterion_id +
                                        "' не найден в рубрикаторе.");
        }

        Evaluation eval =
            EvaluationFactory::create(student_id, criterion.value(), score);
        evalRepo->save(eval);
        std::cout << "Успешно: Оценка " << score << " выставлена студенту "
                  << student_id << " по критерию " << criterion_id << ".\n";
    }

    FinalGrade getStudentFinalGrade(const std::string& student_id)
    {
        auto evals = evalRepo->getByStudent(student_id);
        auto criteria = rubricRepo->getAll();
        double total = strategy->calculate(evals, criteria);
        return FinalGrade{student_id, total};
    }

    std::optional<Student> getStudent(const std::string& id)
    {
        return studentRepo->get(id);
    }
    std::unordered_map<std::string, Criterion> getAllCriteria()
    {
        return rubricRepo->getAll();
    }
};

// ==========================================
// 3. ИНФРАСТРУКТУРА (Infrastructure Layer)
// ==========================================

class InMemoryStudentRepo: public IStudentRepository
{
    std::unordered_map<std::string, Student> data;

public:
    void save(const Student& student) override { data[student.id] = student; }
    std::optional<Student> get(const std::string& id) const override
    {
        auto it = data.find(id);
        if(it != data.end())
            return it->second;
        return std::nullopt;
    }
};

class InMemoryRubricRepo: public IRubricRepository
{
    std::unordered_map<std::string, Criterion> data;

public:
    void save(const Criterion& criterion) override
    {
        data[criterion.id] = criterion;
    }
    std::optional<Criterion> get(const std::string& id) const override
    {
        auto it = data.find(id);
        if(it != data.end())
            return it->second;
        return std::nullopt;
    }
    std::unordered_map<std::string, Criterion> getAll() const override
    {
        return data;
    }
};

class InMemoryEvalRepo: public IEvaluationRepository
{
    std::vector<Evaluation> data;

public:
    void save(const Evaluation& eval) override { data.push_back(eval); }
    std::vector<Evaluation>
    getByStudent(const std::string& student_id) const override
    {
        std::vector<Evaluation> result;
        for(const auto& e: data)
            if(e.student_id == student_id)
                result.push_back(e);
        return result;
    }
};

// --- Обновленный Фасад с интерактивным меню ---
class ConsoleFacade
{
private:
    std::shared_ptr<POSApplication> app;

    // Вспомогательные функции для безопасного ввода
    void clearInput()
    {
        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
    }

    double readDouble(const std::string& prompt)
    {
        double val;
        while(true)
        {
            std::cout << prompt;
            if(std::cin >> val)
                return val;
            std::cout << "Ошибка: введите число.\n";
            clearInput();
        }
    }

    std::string readString(const std::string& prompt)
    {
        std::string val;
        std::cout << prompt;
        std::getline(std::cin, val);
        return val;
    }

public:
    ConsoleFacade(std::shared_ptr<POSApplication> a): app(a) {}

    void runInteractive()
    {
        while(true)
        {
            std::cout << "\n=== МЕНЮ МОДУЛЯ ПОС ===\n"
                      << "1. Добавить студента\n"
                      << "2. Добавить критерий\n"
                      << "3. Выставить оценку\n"
                      << "4. Посчитать итоговый балл студента\n"
                      << "5. Запустить демо-сценарий (автоматически)\n"
                      << "0. Выход\n"
                      << "Выберите действие: ";

            int choice;
            if(!(std::cin >> choice))
            {
                std::cout << "Ошибка ввода. Введите цифру.\n";
                clearInput();
                continue;
            }
            clearInput();  // Очищаем буфер после ввода цифры

            try
            {
                if(choice == 1)
                {
                    std::string id = readString("Введите ID студента: ");
                    std::string name = readString("Введите имя студента: ");
                    app->addStudent(id, name);
                    std::cout << "Студент добавлен.\n";
                }
                else if(choice == 2)
                {
                    std::string id = readString("Введите ID критерия: ");
                    std::string name =
                        readString("Введите название критерия: ");
                    double max_s = readDouble("Введите максимальный балл: ");
                    double weight =
                        readDouble("Введите вес (вклад в итог, от 0 до 1): ");
                    app->addCriterion(id, name, max_s, weight);
                    std::cout << "Критерий добавлен.\n";
                }
                else if(choice == 3)
                {
                    std::string sid = readString("Введите ID студента: ");
                    std::string cid = readString("Введите ID критерия: ");
                    double score = readDouble("Введите балл: ");
                    app->gradeStudent(sid, cid, score);
                }
                else if(choice == 4)
                {
                    std::string sid = readString("Введите ID студента: ");
                    auto student = app->getStudent(sid);
                    if(!student)
                    {
                        std::cout << "Студент не найден.\n";
                    }
                    else
                    {
                        auto fg = app->getStudentFinalGrade(sid);
                        std::cout << "Итоговый балл для " << student->name
                                  << ": " << fg.total_score << "\n";
                    }
                }
                else if(choice == 5)
                {
                    runDemo();  // Вызываем старую демонстрацию
                }
                else if(choice == 0)
                {
                    std::cout << "Выход из программы.\n";
                    break;
                }
                else
                {
                    std::cout << "Неверный пункт меню.\n";
                }
            }
            catch(const std::exception& e)
            {
                std::cout << "[Ошибка Домена]: " << e.what() << "\n";
            }
        }
    }

    void runDemo()
    {
        std::cout << "\n--- ДЕМО-СЦЕНАРИЙ ---\n";
        app->addStudent("s1", "Иван Иванов");
        app->addCriterion("c1", "Домашнее задание", 10, 0.4);
        app->addCriterion("c2", "Экзамен", 100, 0.6);
        app->gradeStudent("s1", "c1", 8);
        app->gradeStudent("s1", "c2", 80);
        try
        {
            app->gradeStudent("s1", "c1", 12);
        }
        catch(const std::exception& e)
        {
            std::cout << "[Ошибка Домена]: " << e.what() << "\n";
        }
        auto fg = app->getStudentFinalGrade("s1");
        std::cout << "Итоговый балл для Ивана: " << fg.total_score << "\n";
        std::cout << "----------------------\n";
    }
};

// ==========================================
// 4. СБОРКА (Composition Root)
// ==========================================
int main()
{
    auto studentRepo = std::make_shared<InMemoryStudentRepo>();
    auto rubricRepo = std::make_shared<InMemoryRubricRepo>();
    auto evalRepo = std::make_shared<InMemoryEvalRepo>();
    auto strategy = std::make_shared<WeightedGradeStrategy>();

    auto app = std::make_shared<POSApplication>(studentRepo, rubricRepo,
                                                evalRepo, strategy);

    ConsoleFacade ui(app);
    ui.runInteractive();  // Запуск интерактивного режима

    return 0;
}