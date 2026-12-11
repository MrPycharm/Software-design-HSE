#include <cmath>
#include <iomanip>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// ==========================================
// 1. СЛОЙ ДОМЕНА (Domain Layer)
// ==========================================

// --- Сущности (Entities) ---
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

// --- Объект-значение (Value Object) ---
// Иммутабельный, без ID. Определяется только своими атрибутами.
struct FinalGrade
{
    std::string student_id;
    double total_score;
};

// --- Domain Service / Поведенческий паттерн: Стратегия (Strategy) ---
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
                // Нормализуем оценку и умножаем на вес
                double normalized = (ev.score / crit.max_score) * crit.weight;
                final_score += normalized;
            }
        }
        // Округляем до 2 знаков
        return std::round(final_score * 100.0) / 100.0;
    }
};

// --- Порождающий паттерн: Фабричный метод (Factory Method) ---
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

// --- Порты (Интерфейсы репозиториев) ---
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

// --- Use Cases (Сценарии использования) ---
class POSApplication
{
private:
    std::shared_ptr<IStudentRepository> studentRepo;
    std::shared_ptr<IRubricRepository> rubricRepo;
    std::shared_ptr<IEvaluationRepository> evalRepo;
    std::shared_ptr<IGradeCalculationStrategy> strategy;

public:
    // Внедрение зависимостей (DI) через конструктор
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
            throw std::invalid_argument("Студент не найден");

        auto criterion = rubricRepo->get(criterion_id);
        if(!criterion.has_value())
            throw std::invalid_argument("Критерий не найден в рубрикаторе");

        // Вызов Фабрики
        Evaluation eval =
            EvaluationFactory::create(student_id, criterion.value(), score);
        evalRepo->save(eval);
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
};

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


class ConsoleFacade
{
private:
    std::shared_ptr<POSApplication> app;

public:
    ConsoleFacade(std::shared_ptr<POSApplication> a): app(a) {}

    void runDemo()
    {
        std::cout << "=== ДЕМОНСТРАЦИЯ РАБОТЫ МОДУЛЯ ПОС ===\n\n";
        app->addStudent("s1", "Иван Иванов");
        app->addCriterion("c1", "Домашнее задание", 10, 0.4);
        app->addCriterion("c2", "Экзамен", 100, 0.6);
        std::cout << "Выставляем оценки...\n";
        app->gradeStudent("s1", "c1", 8);
        app->gradeStudent("s1", "c2", 80);
        try
        {
            std::cout << "Пытаемся поставить 12 из 10...\n";
            app->gradeStudent("s1", "c1", 12);
        }
        catch(const std::exception& e)
        {
            std::cout << "[Ошибка] Инвариант сработал: " << e.what() << "\n";
        }
        auto final_grade = app->getStudentFinalGrade("s1");
        auto student = app->getStudent("s1");

        std::cout << "\nИтоговый балл для " << student->name << ": "
                  << final_grade.total_score << "\n";
        std::cout
            << "Ожидалось: (8/10)*0.4 + (80/100)*0.6 = 0.32 + 0.48 = 0.8\n";
    }
};

int main()
{
    auto studentRepo = std::make_shared<InMemoryStudentRepo>();
    auto rubricRepo = std::make_shared<InMemoryRubricRepo>();
    auto evalRepo = std::make_shared<InMemoryEvalRepo>();
    auto strategy = std::make_shared<WeightedGradeStrategy>();
    
    auto app = std::make_shared<POSApplication>(studentRepo, rubricRepo,
                                                evalRepo, strategy);
    ConsoleFacade ui(app);
    ui.runDemo();

    return 0;
}